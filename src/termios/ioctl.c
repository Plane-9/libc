#include "internal/path.h"
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static unsigned short value(const char *text, const char *key) {
  size_t n = strlen(key);
  for (const char *line = text; line; line = strchr(line, '\n')) {
    line += *line == '\n';
    if (strncmp(line, key, n) == 0 && line[n] == ' ')
      return (unsigned short)strtoul(line + n + 1, NULL, 10);
  }
  return 0;
}

static int window_size(int fd, struct winsize *ws) {
  char state[256];
  if (!isatty(fd) || __read_text("/dev/consctl", state, sizeof state) < 0)
    return -1;
  ws->ws_row = value(state, "rows");
  ws->ws_col = value(state, "cols");
  ws->ws_xpixel = value(state, "width");
  ws->ws_ypixel = value(state, "height");
  return 0;
}

int ioctl(int fd, unsigned long request, ...) {
  if (request == TIOCGWINSZ) {
    va_list ap;
    va_start(ap, request);
    struct winsize *ws = va_arg(ap, struct winsize *);
    va_end(ap);
    return window_size(fd, ws);
  }
  __stat_t st;
  if (__fstat((uint32_t)fd, &st) < 0 && errno == EBADF)
    return -1;
  errno = ENOSYS;
  return -1;
}
