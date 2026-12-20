#pragma once

#include <sys/types.h>
#include <time.h>

struct timeval {
  time_t tv_sec;       /* seconds */
  suseconds_t tv_usec; /* microseconds */
};

struct timezone {
  int tz_minuteswest;
  int tz_dsttime;
};

int gettimeofday(struct timeval *restrict tv, void *restrict tz);
