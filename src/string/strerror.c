#include <errno.h>
#include <signal.h>
#include <string.h>

char *strerror(int e) {
  switch (e) {
  case 0:
    return "Success";
  case EPERM:
    return "Operation not permitted";
  case ENOENT:
    return "No such file or directory";
  case EINTR:
    return "Interrupted";
  case EIO:
    return "I/O error";
  case E2BIG:
    return "Argument list too long";
  case ENOEXEC:
    return "Exec format error";
  case EBADF:
    return "Bad file descriptor";
  case EAGAIN:
    return "Resource temporarily unavailable";
  case ENOMEM:
    return "Out of memory";
  case EFAULT:
    return "Bad address";
  case EEXIST:
    return "File exists";
  case EXDEV:
    return "Cross-device link";
  case ENOTDIR:
    return "Not a directory";
  case EISDIR:
    return "Is a directory";
  case EINVAL:
    return "Invalid argument";
  case ENOTTY:
    return "Not a terminal";
  case EFBIG:
    return "File too large";
  case ENOSPC:
    return "No space left on device";
  case ESPIPE:
    return "Illegal seek";
  case EPIPE:
    return "Broken pipe";
  case EDOM:
    return "Argument out of domain";
  case ERANGE:
    return "Result out of range";
  case ENAMETOOLONG:
    return "File name too long";
  case ESRCH:
    return "No such process";
  case EACCES:
    return "Permission denied";
  case ECHILD:
    return "No child processes";
  case EBUSY:
    return "Device or resource busy";
  case ENODEV:
    return "No such device";
  case EMFILE:
    return "Too many open files";
  case ELOOP:
    return "Too many levels of symbolic links";
  case EOPNOTSUPP:
    return "Operation not supported";
  case ENOSYS:
    return "Function not implemented";
  case ENOTEMPTY:
    return "Directory not empty";
  case EOVERFLOW:
    return "Value too large";
  case EILSEQ:
    return "Illegal byte sequence";
  case ETIMEDOUT:
    return "Timed out";
  case ENOTSOCK:
    return "Not a socket";
  case EDESTADDRREQ:
    return "Destination address required";
  case EMSGSIZE:
    return "Message too long";
  case ENOPROTOOPT:
    return "Protocol option not available";
  case EPROTONOSUPPORT:
    return "Protocol not supported";
  case EAFNOSUPPORT:
    return "Address family not supported";
  case EADDRINUSE:
    return "Address already in use";
  case EADDRNOTAVAIL:
    return "Address not available";
  case ENETDOWN:
    return "Network is down";
  case ENETUNREACH:
    return "Network is unreachable";
  case ECONNABORTED:
    return "Connection aborted";
  case ECONNRESET:
    return "Connection reset by peer";
  case ENOBUFS:
    return "No buffer space available";
  case EISCONN:
    return "Already connected";
  case ENOTCONN:
    return "Not connected";
  case ECONNREFUSED:
    return "Connection refused";
  case EHOSTUNREACH:
    return "No route to host";
  case EALREADY:
    return "Connection already in progress";
  case EINPROGRESS:
    return "Operation in progress";
  default:
    return "Unknown error";
  }
}

int strerror_r(int errnum, char *buf, size_t len) {
  const char *msg = strerror(errnum);
  size_t n = strlen(msg);
  if (n >= len) {
    if (len) {
      memcpy(buf, msg, len - 1);
      buf[len - 1] = '\0';
    }
    return ERANGE;
  }
  memcpy(buf, msg, n + 1);
  return 0;
}

static const char *const signals[NSIG] = {
    [SIGHUP] = "Hangup",
    [SIGINT] = "Interrupt",
    [SIGQUIT] = "Quit",
    [SIGILL] = "Illegal instruction",
    [SIGTRAP] = "Trace/breakpoint trap",
    [SIGABRT] = "Aborted",
    [SIGBUS] = "Bus error",
    [SIGFPE] = "Floating point exception",
    [SIGKILL] = "Killed",
    [SIGUSR1] = "User defined signal 1",
    [SIGSEGV] = "Segmentation fault",
    [SIGUSR2] = "User defined signal 2",
    [SIGPIPE] = "Broken pipe",
    [SIGALRM] = "Alarm clock",
    [SIGTERM] = "Terminated",
    [SIGCHLD] = "Child exited",
    [SIGCONT] = "Continued",
    [SIGSTOP] = "Stopped (signal)",
    [SIGTSTP] = "Stopped",
    [SIGTTIN] = "Stopped (tty input)",
    [SIGTTOU] = "Stopped (tty output)",
    [SIGURG] = "Urgent I/O condition",
    [SIGXCPU] = "CPU time limit exceeded",
    [SIGXFSZ] = "File size limit exceeded",
    [SIGVTALRM] = "Virtual timer expired",
    [SIGPROF] = "Profiling timer expired",
    [SIGWINCH] = "Window changed",
    [SIGIO] = "I/O possible",
    [SIGSYS] = "Bad system call",
};

char *strsignal(int sig) {
  if (sig <= 0 || sig >= NSIG || !signals[sig])
    return "Unknown signal";
  return (char *)signals[sig];
}
