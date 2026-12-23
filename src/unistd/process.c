#include "internal/lock.h"
#include "internal/path.h"
#include "internal/pthread.h"
#include "unistd/internal.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

size_t __join_num(char *out, const char *prefix, unsigned long n,
                  const char *suffix) {
  char digits[20];
  size_t i = sizeof digits;
  do {
    digits[--i] = (char)('0' + n % 10);
    n /= 10;
  } while (n);

  size_t len = strlen(prefix);
  memcpy(out, prefix, len);
  memcpy(out + len, digits + i, sizeof digits - i);
  len += sizeof digits - i;
  strcpy(out + len, suffix);
  return len + strlen(suffix);
}

static const char *field(const char *text, const char *key) {
  size_t n = strlen(key);
  while (*text) {
    if (strncmp(text, key, n) == 0 && text[n] == ' ')
      return text + n + 1;
    const char *nl = strchr(text, '\n');
    if (!nl)
      break;
    text = nl + 1;
  }
  return NULL;
}

/* ---------- processes and groups ---------- */

static long status_field(pid_t pid, const char *key) {
  char path[40], text[512];
  if (pid == 0)
    strcpy(path, "/proc/self/status");
  else
    __join_num(path, "/proc/", (unsigned)pid, "/status");

  if (pid < 0 || __read_text(path, text, sizeof text) < 0) {
    errno = ESRCH;
    return -1;
  }
  const char *v = field(text, key);
  return v ? strtol(v, NULL, 10) : -1;
}

pid_t getpid(void) { return (pid_t)status_field(0, "process"); }
pid_t getppid(void) { return (pid_t)status_field(0, "parent"); }
pid_t getpgid(pid_t pid) { return (pid_t)status_field(pid, "group"); }
pid_t getpgrp(void) { return getpgid(0); }
pid_t getsid(pid_t pid) { return getpgid(pid); }

int setpgid(pid_t pid, pid_t pgid) {
  if (pid < 0 || pgid < 0) {
    errno = EINVAL;
    return -1;
  }
  if (!pid)
    pid = getpid();
  if (!pgid)
    pgid = pid;

  char path[40], cmd[32];
  __join_num(path, "/proc/", (unsigned)pid, "/ctrl");
  size_t n = __join_num(cmd, "group ", (unsigned)pgid, "");

  int64_t fd = __open(path, __OPEN_FLAG_WRITE);
  if (fd < 0)
    return -1;
  int64_t r = __write((uint32_t)fd, cmd, n, __CURRENT_OFFSET);
  int saved = errno;
  __close((uint32_t)fd);
  errno = saved;
  return r < 0 ? -1 : 0;
}

pid_t setpgrp(void) { return setpgid(0, 0) < 0 ? -1 : getpgrp(); }

pid_t setsid(void) {
  pid_t pid = getpid();
  if (getpgrp() == pid) {
    errno = EPERM;
    return -1;
  }
  return setpgid(0, 0) < 0 ? -1 : pid;
}

/* ---------- users ---------- */

static int read_user(char *text, size_t cap) {
  return __read_text("/proc/self/user", text, cap) < 0 ? -1 : 0;
}

static unsigned user_field(const char *key) {
  char text[1024];
  if (read_user(text, sizeof text) < 0)
    return (unsigned)-1;
  const char *v = field(text, key);
  return v ? (unsigned)strtoul(v, NULL, 10) : (unsigned)-1;
}

uid_t getuid(void) { return user_field("uid"); }
uid_t geteuid(void) { return getuid(); }
gid_t getgid(void) { return user_field("gid"); }
gid_t getegid(void) { return getgid(); }

int getgroups(int size, gid_t list[]) {
  char text[1024];
  if (size < 0) {
    errno = EINVAL;
    return -1;
  }
  if (read_user(text, sizeof text) < 0)
    return -1;

  int count = 0;
  const char *p = field(text, "groups");
  while (p && *p >= '0' && *p <= '9') {
    char *end;
    gid_t g = (gid_t)strtoul(p, &end, 10);
    if (size) {
      if (count >= size) {
        errno = EINVAL;
        return -1;
      }
      list[count] = g;
    }
    count++;
    p = *end == ' ' ? end + 1 : end;
  }
  return count;
}

int __in_group(gid_t gid) {
  if (gid == getgid())
    return 1;
  gid_t list[64];
  int n = getgroups(64, list);
  for (int i = 0; i < n; i++)
    if (list[i] == gid)
      return 1;
  return 0;
}

/* The kernel cannot change credentials: only a no-op change succeeds. */
static int keep_id(unsigned wanted, unsigned current) {
  if (wanted == (unsigned)-1 || wanted == current)
    return 0;
  errno = EPERM;
  return -1;
}

int setuid(uid_t uid) { return setreuid(uid, uid); }
int setgid(gid_t gid) { return setregid(gid, gid); }

int setreuid(uid_t ruid, uid_t euid) {
  uid_t uid = getuid();
  return keep_id(ruid, uid) || keep_id(euid, uid) ? -1 : 0;
}

int setregid(gid_t rgid, gid_t egid) {
  gid_t gid = getgid();
  return keep_id(rgid, gid) || keep_id(egid, gid) ? -1 : 0;
}

/* The kernel has no notion of a login name; only the environment does. */
char *getlogin(void) {
  char *name = getenv("LOGNAME");
  if (!name)
    name = getenv("USER");
  if (!name)
    errno = ENOENT;
  return name;
}

char *cuserid(char *buf) {
  static char own[L_cuserid];
  char *out = buf ? buf : own;
  const char *name = getlogin();
  if (!name || strlen(name) >= L_cuserid) {
    if (buf)
      buf[0] = '\0';
    return buf;
  }
  return strcpy(out, name);
}

/* ---------- fork ---------- */

#define ATFORK_MAX 32

static struct {
  void (*prepare)(void), (*parent)(void), (*child)(void);
} atfork[ATFORK_MAX];
static int atfork_count;

int pthread_atfork(void (*prepare)(void), void (*parent)(void),
                   void (*child)(void)) {
  if (atfork_count == ATFORK_MAX)
    return ENOMEM;
  atfork[atfork_count].prepare = prepare;
  atfork[atfork_count].parent = parent;
  atfork[atfork_count].child = child;
  atfork_count++;
  return 0;
}

pid_t fork(void) {
  for (int i = atfork_count - 1; i >= 0; i--)
    if (atfork[i].prepare)
      atfork[i].prepare();

  __env_fork_lock();
  __atexit_fork_lock();
  __stdio_fork_lock();
  __malloc_fork_lock();
  pid_t pid = (pid_t)__rfork(__RFORK_FLAGS_RFPROC | __RFORK_FLAGS_RFFD, NULL);
  if (pid == 0)
    __pthread_fork_child();
  __malloc_fork_unlock();
  __stdio_fork_unlock(pid == 0);
  __atexit_fork_unlock();
  __env_fork_unlock();

  for (int i = 0; i < atfork_count; i++) {
    void (*hook)(void) = pid == 0 ? atfork[i].child : atfork[i].parent;
    if (hook)
      hook();
  }
  return pid;
}

/* A full fork is a valid vfork. */
pid_t vfork(void) { return fork(); }
