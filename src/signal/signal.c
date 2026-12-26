#include "internal/pthread.h"
#include "internal/syscall.h"
#include "signal/internal.h"
#include "unistd/internal.h"
#include <errno.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#define BIT(sig) (1UL << (sig))
#define UNBLOCKABLE (BIT(SIGKILL) | BIT(SIGSTOP))

/* The note that stands for each signal. */
static const char *const notes[NSIG] = {
    [SIGHUP] = "hangup",    [SIGINT] = "interrupt",  [SIGQUIT] = "quit",
    [SIGILL] = "illegal",   [SIGTRAP] = "trap",      [SIGABRT] = "abort",
    [SIGBUS] = "bus",       [SIGFPE] = "fpe",        [SIGUSR1] = "usr1",
    [SIGSEGV] = "segv",     [SIGUSR2] = "usr2",      [SIGPIPE] = "pipe",
    [SIGALRM] = "alarm",    [SIGTERM] = "terminate", [SIGCHLD] = "child",
    [SIGCONT] = "continue", [SIGTSTP] = "tstp",      [SIGTTIN] = "ttin",
    [SIGTTOU] = "ttou",     [SIGURG] = "urgent",     [SIGWINCH] = "winch",
    [SIGKILL] = "kill",     [SIGXCPU] = "xcpu",      [SIGXFSZ] = "xfsz",
    [SIGVTALRM] = "vtalrm", [SIGPROF] = "prof",      [SIGIO] = "io",
    [SIGSYS] = "sys",
};

static struct sigaction actions[NSIG];
static _Thread_local sigset_t blocked;
static sigset_t pending;
static int installed;
/* Set when a handler ran on this thread. */
static _Thread_local int caught;
/* What the running note handler of this thread interrupted. */
static _Thread_local struct __saved *interrupted;

sigset_t __get_sigmask(void) { return blocked; }
void __set_sigmask(sigset_t mask) { blocked = mask; }

int __note_signal(const char *note, size_t len) {
  for (int sig = 1; sig < NSIG; sig++)
    if (notes[sig] && strlen(notes[sig]) == len &&
        memcmp(notes[sig], note, len) == 0)
      return sig;
  return 0;
}

_Noreturn void __die(int sig) { __exit_note(notes[sig], strlen(notes[sig])); }

static int valid(int sig) { return sig > 0 && sig < NSIG; }

static void deliver(int sig);

static void deliver_pending(void) {
  sigset_t ready;
  while ((ready = __atomic_load_n(&pending, __ATOMIC_SEQ_CST) & ~blocked)) {
    int sig = __builtin_ctzl(ready);
    __atomic_fetch_and(&pending, ~BIT(sig), __ATOMIC_SEQ_CST);
    deliver(sig);
  }
}

/* Stopping is not supported, so the stop signals are ignored by default.
 * The kernel does the same with their notes. */
static int ignored_by_default(int sig) {
  return sig == SIGCHLD || sig == SIGCONT || sig == SIGURG || sig == SIGWINCH ||
         sig == SIGTSTP || sig == SIGTTIN || sig == SIGTTOU;
}

static void deliver(int sig) {
  if (blocked & BIT(sig)) {
    __atomic_fetch_or(&pending, BIT(sig), __ATOMIC_SEQ_CST);
    return;
  }
  struct sigaction act = actions[sig];
  if (act.sa_handler == SIG_IGN)
    return;
  if (act.sa_handler == SIG_DFL) {
    /* The program that started this one may have ignored the signal. */
    if (!ignored_by_default(sig) &&
        __noteact(notes[sig], __NOTE_READ) != __NOTE_IGNORE)
      __die(sig);
    return;
  }

  caught = 1;
  if (act.sa_flags & SA_RESETHAND)
    sigaction(sig, &(struct sigaction){.sa_handler = SIG_DFL}, NULL);

  sigset_t old = blocked;
  blocked |= act.sa_mask & ~UNBLOCKABLE;
  if (!(act.sa_flags & SA_NODEFER))
    blocked |= BIT(sig);

  if (act.sa_flags & SA_SIGINFO) {
    siginfo_t info = {.si_signo = sig};
    act.sa_sigaction(sig, &info, NULL);
  } else {
    act.sa_handler(sig);
  }
  blocked = old;
}

/* The instruction that caused one of these would only cause it again. */
static int is_fault(int sig) {
  return sig == SIGSEGV || sig == SIGFPE || sig == SIGILL || sig == SIGBUS;
}

static void on_note(struct __saved *saved, const char *note, size_t len) {
  uint64_t start = (uint64_t)__sleep_unless;
  if (saved->rip > start && saved->rip < (uint64_t)__sleep_unless_end)
    saved->rip = start;
  int error = errno;
  int sig = __note_signal(note, len);
  if (!sig) /* a note that is no signal ends the process, as usual */
    __exit_note(note, len);
  if (is_fault(sig) && blocked & BIT(sig))
    __die(sig);
  interrupted = saved;
  deliver(sig);
  deliver_pending();
  interrupted = NULL;
  errno = error;
  __noted(saved);
  __die(SIGSEGV); /* noted only returns if the saved state is bad */
}

void __leave_handler(uint64_t sp, void (*then)(jmp_buf, int), jmp_buf env,
                     int val) {
  struct __saved *saved = interrupted;
  if (!saved || sp < (uint64_t)saved)
    return;
  interrupted = NULL;
  saved->rip = (uint64_t)then;
  saved->rsp = (sp & ~15UL) - 8; /* as after a call */
  saved->rflags = 0;
  saved->rdi = (uint64_t)env;
  saved->rsi = (uint64_t)val;
  __noted(saved);
  __die(SIGSEGV);
}

static int install(void) {
  if (installed)
    return 0;
  if (__notify((void (*)(void))on_note) < 0)
    return -1;
  installed = 1;
  return 0;
}

int sigaction(int sig, const struct sigaction *restrict act,
              struct sigaction *restrict old) {
  if (!valid(sig) || (act && (BIT(sig) & UNBLOCKABLE))) {
    errno = EINVAL;
    return -1;
  }
  struct sigaction previous = actions[sig];
  uint64_t action = __NOTE_READ;
  if (act) {
    int caught = act->sa_handler != SIG_DFL && act->sa_handler != SIG_IGN;
    if (caught && install() < 0)
      return -1;
    actions[sig] = *act;
    action = caught                       ? __NOTE_CATCH
             : act->sa_handler == SIG_IGN ? __NOTE_IGNORE
                                          : __NOTE_DEFAULT;
  }
  if (notes[sig]) {
    int64_t before = __noteact(notes[sig], action);
    if (before < 0)
      return -1;
    /* Ignored since before this program started. */
    if (before == __NOTE_IGNORE && previous.sa_handler == SIG_DFL)
      previous.sa_handler = SIG_IGN;
  }
  if (old)
    *old = previous;
  return 0;
}

__sighandler_t signal(int sig, __sighandler_t handler) {
  struct sigaction act = {.sa_handler = handler, .sa_flags = SA_RESTART};
  struct sigaction old;
  return sigaction(sig, &act, &old) < 0 ? SIG_ERR : old.sa_handler;
}

int raise(int sig) {
  if (!valid(sig)) {
    errno = EINVAL;
    return -1;
  }
  if (sig == SIGKILL)
    __die(sig);
  if (sig != SIGSTOP) {
    deliver(sig);
    deliver_pending();
  }
  return 0;
}

static int write_proc(pid_t pid, const char *file, const char *text) {
  char path[40];
  __join_num(path, "/proc/", (unsigned)pid, file);
  int64_t fd = __open(path, __OPEN_FLAG_WRITE);
  if (fd < 0) {
    if (errno == ENOENT)
      errno = ESRCH;
    else if (errno == EACCES)
      errno = EPERM;
    return -1;
  }
  int64_t r = __write((uint32_t)fd, text, strlen(text), __CURRENT_OFFSET);
  int saved = errno == ENOENT ? ESRCH : errno == EACCES ? EPERM : errno;
  __close((uint32_t)fd);
  errno = saved;
  return r < 0 ? -1 : 0;
}

/* A negative pid names a group */
int kill(pid_t pid, int sig) {
  if (sig != 0 && !valid(sig)) {
    errno = EINVAL;
    return -1;
  }
  int group = pid <= 0;
  if (pid == -1) { /* "every process" */
    errno = ENOSYS;
    return -1;
  }
  if (pid == 0 && (pid = getpgrp()) < 0)
    return -1;
  if (pid < 0)
    pid = -pid;

  if (sig == 0)
    return getpgid(pid) < 0 ? -1 : 0;
  if (!notes[sig]) { /* SIGSTOP */
    errno = ENOSYS;
    return -1;
  }
  return write_proc(pid, group ? "/notepg" : "/note", notes[sig]);
}

int killpg(pid_t group, int sig) {
  if (group < 0 || group == 1) {
    errno = EINVAL;
    return -1;
  }
  return kill(-group, sig);
}

int sigemptyset(sigset_t *set) {
  *set = 0;
  return 0;
}

int sigfillset(sigset_t *set) {
  *set = (BIT(NSIG) - 1) & ~1UL;
  return 0;
}

int sigaddset(sigset_t *set, int sig) {
  if (!valid(sig)) {
    errno = EINVAL;
    return -1;
  }
  *set |= BIT(sig);
  return 0;
}

int sigdelset(sigset_t *set, int sig) {
  if (!valid(sig)) {
    errno = EINVAL;
    return -1;
  }
  *set &= ~BIT(sig);
  return 0;
}

int sigismember(const sigset_t *set, int sig) {
  if (!valid(sig)) {
    errno = EINVAL;
    return -1;
  }
  return (*set & BIT(sig)) != 0;
}

int sigprocmask(int how, const sigset_t *restrict set, sigset_t *restrict old) {
  sigset_t previous = blocked;
  if (set) {
    sigset_t next;
    if (how == SIG_BLOCK)
      next = blocked | *set;
    else if (how == SIG_UNBLOCK)
      next = blocked & ~*set;
    else if (how == SIG_SETMASK)
      next = *set;
    else {
      errno = EINVAL;
      return -1;
    }
    next &= ~UNBLOCKABLE;
    if (next && install() < 0)
      return -1;
    blocked = next;
  }
  if (old)
    *old = previous;
  deliver_pending();
  return 0;
}

int sigpending(sigset_t *set) {
  *set = __atomic_load_n(&pending, __ATOMIC_SEQ_CST) & blocked;
  return 0;
}

int pause(void) {
  caught = 0;
  while (!caught)
    __sleep_unless(1000 * 60 * 60, &caught);
  errno = EINTR;
  return -1;
}

int sigsuspend(const sigset_t *mask) {
  if (install() < 0)
    return -1;
  sigset_t old = blocked;
  caught = 0;
  blocked = *mask & ~UNBLOCKABLE;
  deliver_pending();
  while (!caught)
    __sleep_unless(1000 * 60 * 60, &caught);
  blocked = old;
  deliver_pending();
  errno = EINTR;
  return -1;
}
