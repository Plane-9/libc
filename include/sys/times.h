#pragma once

#include <time.h>

struct tms {
  clock_t tms_utime;
  clock_t tms_stime;
  clock_t tms_cutime;
  clock_t tms_cstime;
};

/* Returns a time in ticks of sysconf(_SC_CLK_TCK). The kernel does not count
 * the processor time of a process, so `buf` is all 0. */
clock_t times(struct tms *buf);
