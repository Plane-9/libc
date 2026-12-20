#include "internal/syscall.h"
#include <stdio.h>

int remove(const char *path) { return __remove(path) < 0 ? -1 : 0; }

int rename(const char *old_path, const char *new_path) {
  return __rename(old_path, new_path) < 0 ? -1 : 0;
}
