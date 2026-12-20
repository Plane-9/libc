#include "path.h"
#include <errno.h>

long __read_text(const char *path, char *buf, size_t cap) {
  int64_t fd = __open(path, __OPEN_FLAG_READ);
  if (fd < 0)
    return -1;

  size_t len = 0;
  int64_t n = 0;
  while (len < cap - 1) {
    n = __read((uint32_t)fd, buf + len, cap - 1 - len, __CURRENT_OFFSET);
    if (n <= 0)
      break;
    len += (size_t)n;
  }
  int saved = errno;
  __close((uint32_t)fd);
  errno = saved;
  if (n < 0)
    return -1;
  buf[len] = '\0';
  return (long)len;
}

long __getcwd(char buf[__PATH_MAX]) {
  long n = __read_text("/proc/self/cwd", buf, __PATH_MAX);
  if (n > 0 && buf[n - 1] == '\n')
    buf[--n] = '\0';
  return n;
}
