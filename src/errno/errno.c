#include <errno.h>

_Thread_local int errno;

int *__errno_location(void) { return &errno; }

long __syscall_ret(long ret) {
  if (ret < 0) {
    errno = (int)-ret;
    return -1;
  }
  return ret;
}
