#include "internal/syscall.h"
#include <utime.h>

/* A null `times` means now. */
int utime(const char *path, const struct utimbuf *times) {
  time_t now = times ? times->modtime : time(NULL);
  if (now == (time_t)-1 && !times)
    return -1;
  __stat_changes_t c = {.mask = __SETSTAT_MTIME, .mtime = (uint64_t)now};
  return __setstat(path, &c) < 0 ? -1 : 0;
}
