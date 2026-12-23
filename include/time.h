#pragma once

#include <stddef.h>

typedef long long time_t;
typedef long clock_t;
typedef int clockid_t;

#define CLOCKS_PER_SEC 1000000L
#define TIME_UTC 1
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 1

struct tm {
  int tm_sec;   /* seconds after the minute [0-60] */
  int tm_min;   /* minutes after the hour [0-59] */
  int tm_hour;  /* hours since midnight [0-23] */
  int tm_mday;  /* day of the month [1-31] */
  int tm_mon;   /* months since January [0-11] */
  int tm_year;  /* years since 1900 */
  int tm_wday;  /* days since Sunday [0-6] */
  int tm_yday;  /* days since January 1 [0-365] */
  int tm_isdst; /* Daylight Saving Time flag */
};

struct timespec {
  time_t tv_sec; /* seconds */
  long tv_nsec;  /* nanoseconds */
};

int clock_gettime(clockid_t id, struct timespec *ts);
int clock_getres(clockid_t id, struct timespec *ts);
int nanosleep(const struct timespec *request, struct timespec *remaining);
clock_t clock(void);
double difftime(time_t time1, time_t time0);
time_t mktime(struct tm *timeptr);
time_t timegm(struct tm *timeptr);
time_t time(time_t *timer);
int timespec_get(struct timespec *ts, int base);
int timespec_getres(struct timespec *ts, int base);
__attribute__((deprecated)) char *asctime(const struct tm *timeptr);
__attribute__((deprecated)) char *ctime(const time_t *timer);
char *asctime_r(const struct tm *restrict timeptr, char *restrict buf);
char *ctime_r(const time_t *restrict timer, char *restrict buf);
struct tm *gmtime(const time_t *timer);
struct tm *gmtime_r(const time_t *restrict timer, struct tm *restrict buf);
struct tm *localtime(const time_t *timer);
struct tm *localtime_r(const time_t *restrict timer, struct tm *restrict buf);
size_t strftime(char *restrict s, size_t maxsize, const char *restrict format,
                const struct tm *restrict timeptr);
