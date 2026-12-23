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

#define ITIMER_REAL 0
#define ITIMER_VIRTUAL 1
#define ITIMER_PROF 2

struct itimerval {
  struct timeval it_interval;
  struct timeval it_value;
};

int setitimer(int which, const struct itimerval *restrict new_value,
              struct itimerval *restrict old_value);
int getitimer(int which, struct itimerval *value);

#include <sys/select.h>
