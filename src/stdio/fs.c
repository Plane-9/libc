#include "internal/syscall.h"
#include <stdio.h>

int remove(const char *pathname) { return (int)__remove(pathname); }
int rename(const char *oldpath, const char *newpath) {
  return (int)__rename(oldpath, newpath);
}
