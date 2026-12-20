#pragma once

#include <sys/types.h>
#include <time.h>

struct utimbuf {
  time_t actime; /* ignored: the kernel keeps no access time */
  time_t modtime;
};

int utime(const char *path, const struct utimbuf *times);
