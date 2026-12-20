#include "internal/syscall.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

#define CONS_PATH "/dev/cons"

int isatty(int fd) {
  if (fd < 0) {
    errno = EBADF;
    return 0;
  }

  /* Build "/proc/self/fd/<fd>" */
  char link[32] = "/proc/self/fd/";
  char digits[11];
  size_t i = sizeof digits;
  uint32_t v = (uint32_t)fd;
  do {
    digits[--i] = (char)('0' + v % 10);
    v /= 10;
  } while (v);
  memcpy(link + 14, digits + i, sizeof digits - i);
  link[14 + sizeof digits - i] = '\0';

  char target[__PATH_MAX];
  int64_t n = __readsym(link, target);
  if (n < 0) {
    /* ENOENT: no such fd. Anything else: not resolvable to a path. */
    if (errno != ENOENT)
      errno = ENOTTY;
    else
      errno = EBADF;
    return 0;
  }

  if ((size_t)n == sizeof CONS_PATH - 1 &&
      memcmp(target, CONS_PATH, (size_t)n) == 0)
    return 1;

  errno = ENOTTY;
  return 0;
}
