#include "internal/syscall.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#define NS_PER_SEC 1000000000ULL

/* ---------- /dev/time ---------- */

typedef struct {
  uint64_t unix_ns;   /* wall clock, UTC */
  uint64_t uptime_ns; /* time since boot */
  int has_unix;
  int has_uptime;
} devtime_t;

static int read_dev_time(devtime_t *out) {
  int64_t fd = __open("/dev/time", __OPEN_FLAG_READ);
  if (fd < 0)
    return -1;

  char buf[256];
  size_t len = 0;
  while (len < sizeof buf - 1) {
    int64_t n =
        __read((uint32_t)fd, buf + len, sizeof buf - 1 - len, __CURRENT_OFFSET);
    if (n < 0 && errno == EINTR)
      continue;
    if (n <= 0)
      break;
    len += (size_t)n;
  }
  __close((uint32_t)fd);
  buf[len] = '\0';

  out->has_unix = out->has_uptime = 0;
  const char *p = buf;
  while (*p) {
    const char *key = p;
    while (*p && *p != ' ' && *p != '\n')
      p++;
    size_t klen = (size_t)(p - key);
    while (*p == ' ')
      p++;

    uint64_t v = 0;
    int digits = 0;
    while (*p >= '0' && *p <= '9') {
      v = v * 10 + (uint64_t)(*p++ - '0');
      digits = 1;
    }
    while (*p && *p != '\n')
      p++;
    if (*p == '\n')
      p++;

    if (!digits)
      continue;
    if (klen == 4 && memcmp(key, "unix", 4) == 0) {
      out->unix_ns = v;
      out->has_unix = 1;
    } else if (klen == 6 && memcmp(key, "uptime", 6) == 0) {
      out->uptime_ns = v;
      out->has_uptime = 1;
    }
  }
  return 0;
}

/* ---------- calendar math (proleptic Gregorian) ---------- */

static long long fdiv(long long a, long long b) {
  long long q = a / b;
  if (a % b != 0 && ((a < 0) != (b < 0)))
    q--;
  return q;
}

/* Days since 1970-01-01 for y-m-d, m in 1..12. */
static long long days_from_civil(long long y, int m, int d) {
  y -= m <= 2;
  long long era = fdiv(y, 400);
  long long yoe = y - era * 400;
  long long doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

static void civil_from_days(long long z, long long *y, int *m, int *d) {
  z += 719468;
  long long era = fdiv(z, 146097);
  long long doe = z - era * 146097;
  long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long long yr = yoe + era * 400;
  long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  long long mp = (5 * doy + 2) / 153;
  *d = (int)(doy - (153 * mp + 2) / 5 + 1);
  *m = (int)(mp < 10 ? mp + 3 : mp - 9);
  *y = yr + (*m <= 2);
}

// static int is_leap(long long y) {
//   return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
// }

/* ---------- time, clock, timespec ---------- */

time_t time(time_t *timer) {
  devtime_t d;
  if (read_dev_time(&d) < 0 || !d.has_unix) {
    if (!d.has_unix && errno == 0)
      errno = EIO;
    if (timer)
      *timer = (time_t)-1;
    return (time_t)-1;
  }
  time_t t = (time_t)(d.unix_ns / NS_PER_SEC);
  if (timer)
    *timer = t;
  return t;
}

int timespec_get(struct timespec *ts, int base) {
  if (base != TIME_UTC)
    return 0;
  devtime_t d;
  if (read_dev_time(&d) < 0 || !d.has_unix)
    return 0;
  ts->tv_sec = (time_t)(d.unix_ns / NS_PER_SEC);
  ts->tv_nsec = (long)(d.unix_ns % NS_PER_SEC);
  return base;
}

int gettimeofday(struct timeval *restrict tv, void *restrict tz) {
  struct timespec ts;
  if (!timespec_get(&ts, TIME_UTC)) {
    errno = EIO;
    return -1;
  }
  tv->tv_sec = ts.tv_sec;
  tv->tv_usec = ts.tv_nsec / 1000;
  if (tz) /* local time is UTC */
    *(struct timezone *)tz = (struct timezone){0, 0};
  return 0;
}

int timespec_getres(struct timespec *ts, int base) {
  if (base != TIME_UTC)
    return 0;
  ts->tv_sec = 0;
  ts->tv_nsec = 1;
  return base;
}

/* There is no CPU-time source, so this is the time since the first call,
 * measured with uptime. It works for `clock() - start`, but time spent
 * sleeping or blocked counts too. */
clock_t clock(void) {
  static int started;
  static uint64_t base_us;
  devtime_t d;
  if (read_dev_time(&d) < 0 || !d.has_uptime)
    return (clock_t)-1;
  uint64_t now_us = d.uptime_ns / 1000;
  if (!started) {
    started = 1;
    base_us = now_us;
  }
  return (clock_t)(now_us - base_us);
}

/* ---------- broken-down time ---------- */

struct tm *gmtime_r(const time_t *restrict timer, struct tm *restrict tm) {
  long long t = *timer;
  long long days = fdiv(t, 86400);
  long long rem = t - days * 86400;

  long long y;
  int m, d;
  civil_from_days(days, &y, &m, &d);
  if (y - 1900 > INT32_MAX || y - 1900 < INT32_MIN) {
    errno = EOVERFLOW;
    return NULL;
  }

  tm->tm_year = (int)(y - 1900);
  tm->tm_mon = m - 1;
  tm->tm_mday = d;
  tm->tm_hour = (int)(rem / 3600);
  tm->tm_min = (int)(rem % 3600 / 60);
  tm->tm_sec = (int)(rem % 60);
  tm->tm_wday = (int)(((days % 7) + 7 + 4) % 7); /* 1970-01-01 was a Thursday */
  tm->tm_yday = (int)(days - days_from_civil(y, 1, 1));
  tm->tm_isdst = 0;
  return tm;
}

struct tm *gmtime(const time_t *timer) {
  static struct tm buf;
  return gmtime_r(timer, &buf);
}

/* No timezone database yet: local time is UTC. */
struct tm *localtime_r(const time_t *restrict timer, struct tm *restrict buf) {
  return gmtime_r(timer, buf);
}

struct tm *localtime(const time_t *timer) {
  static struct tm buf;
  return localtime_r(timer, &buf);
}

time_t timegm(struct tm *tm) {
  long long months = (long long)tm->tm_year * 12 + tm->tm_mon;
  long long year = 1900 + fdiv(months, 12);
  int mon = (int)(months - fdiv(months, 12) * 12);

  long long days = days_from_civil(year, mon + 1, 1) + (tm->tm_mday - 1);
  long long secs = days * 86400 + (long long)tm->tm_hour * 3600 +
                   (long long)tm->tm_min * 60 + tm->tm_sec;

  time_t t = (time_t)secs;
  if (!gmtime_r(&t, tm))
    return (time_t)-1;
  return t;
}

time_t mktime(struct tm *tm) {
  time_t t = timegm(tm); /* local time == UTC for now */
  tm->tm_isdst = 0;
  return t;
}

/* ---------- asctime / ctime ---------- */

static const char *const wday_abbr[7] = {"Sun", "Mon", "Tue", "Wed",
                                         "Thu", "Fri", "Sat"};
static const char *const wday_full[7] = {"Sunday",    "Monday",   "Tuesday",
                                         "Wednesday", "Thursday", "Friday",
                                         "Saturday"};
static const char *const mon_abbr[12] = {"Jan", "Feb", "Mar", "Apr",
                                         "May", "Jun", "Jul", "Aug",
                                         "Sep", "Oct", "Nov", "Dec"};
static const char *const mon_full[12] = {
    "January", "February", "March",     "April",   "May",      "June",
    "July",    "August",   "September", "October", "November", "December"};

static const char *pick(const char *const *tab, int n, int i) {
  return (i >= 0 && i < n) ? tab[i] : "?";
}

static char *format_asctime(const struct tm *tm, char *buf) {
  snprintf(buf, 26, "%.3s %.3s %2d %.2d:%.2d:%.2d %d\n",
           pick(wday_abbr, 7, tm->tm_wday), pick(mon_abbr, 12, tm->tm_mon),
           tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec,
           1900 + tm->tm_year);
  return buf;
}

char *asctime_r(const struct tm *restrict tm, char *restrict buf) {
  return format_asctime(tm, buf);
}

char *asctime(const struct tm *tm) {
  static char buf[26];
  return format_asctime(tm, buf);
}

char *ctime_r(const time_t *restrict timer, char *restrict buf) {
  struct tm tm;
  if (!localtime_r(timer, &tm))
    return NULL;
  return format_asctime(&tm, buf);
}

char *ctime(const time_t *timer) {
  static char buf[26];
  struct tm tm;
  if (!localtime_r(timer, &tm))
    return NULL;
  return format_asctime(&tm, buf);
}

/* ---------- strftime ---------- */

typedef struct {
  char *p;
  char *end; /* last usable byte; one byte is kept for the NUL */
} sink_t;

static int emit(sink_t *o, const char *s, size_t n) {
  if ((size_t)(o->end - o->p) < n)
    return 0;
  memcpy(o->p, s, n);
  o->p += n;
  return 1;
}

static int emit_str(sink_t *o, const char *s) { return emit(o, s, strlen(s)); }

static int emit_num(sink_t *o, long long v, int width, char pad) {
  char tmp[24], *e = tmp + sizeof tmp, *p = e;
  int neg = v < 0;
  unsigned long long u =
      neg ? 0ULL - (unsigned long long)v : (unsigned long long)v;
  do {
    *--p = (char)('0' + u % 10);
    u /= 10;
  } while (u);
  int digits = (int)(e - p);
  if (neg && pad == '0' && !emit(o, "-", 1))
    return 0;
  for (int i = digits; i < width - (neg && pad == '0'); i++)
    if (!emit(o, &pad, 1))
      return 0;
  if (neg && pad != '0' && !emit(o, "-", 1))
    return 0;
  return emit(o, p, (size_t)digits);
}

static int iso_weeks_in_year(long long y) {
  long long p = (y + y / 4 - y / 100 + y / 400) % 7;
  long long q = ((y - 1) + (y - 1) / 4 - (y - 1) / 100 + (y - 1) / 400) % 7;
  return (p == 4 || q == 3) ? 53 : 52;
}

static void iso_week(const struct tm *tm, long long *year, int *week) {
  long long y = 1900LL + tm->tm_year;
  int wd = (tm->tm_wday + 6) % 7 + 1; /* Monday = 1 .. Sunday = 7 */
  int w = (tm->tm_yday + 1 - wd + 10) / 7;
  if (w < 1) {
    y--;
    w = iso_weeks_in_year(y);
  } else if (w > iso_weeks_in_year(y)) {
    y++;
    w = 1;
  }
  *year = y;
  *week = w;
}

static int fmt(sink_t *o, const char *f, const struct tm *tm) {
  for (; *f; f++) {
    if (*f != '%') {
      if (!emit(o, f, 1))
        return 0;
      continue;
    }
    f++;
    if (*f == 'E' ||
        *f == 'O') /* locale modifiers: no effect in the C locale */
      f++;

    long long year = 1900LL + tm->tm_year;
    int h12 = tm->tm_hour % 12 ? tm->tm_hour % 12 : 12;
    int ok = 1;

    switch (*f) {
    case 'a':
      ok = emit_str(o, pick(wday_abbr, 7, tm->tm_wday));
      break;
    case 'A':
      ok = emit_str(o, pick(wday_full, 7, tm->tm_wday));
      break;
    case 'b':
    case 'h':
      ok = emit_str(o, pick(mon_abbr, 12, tm->tm_mon));
      break;
    case 'B':
      ok = emit_str(o, pick(mon_full, 12, tm->tm_mon));
      break;
    case 'c':
      ok = fmt(o, "%a %b %e %H:%M:%S %Y", tm);
      break;
    case 'C':
      ok = emit_num(o, fdiv(year, 100), 2, '0');
      break;
    case 'd':
      ok = emit_num(o, tm->tm_mday, 2, '0');
      break;
    case 'D':
      ok = fmt(o, "%m/%d/%y", tm);
      break;
    case 'e':
      ok = emit_num(o, tm->tm_mday, 2, ' ');
      break;
    case 'F':
      ok = fmt(o, "%Y-%m-%d", tm);
      break;
    case 'g': {
      long long y;
      int w;
      iso_week(tm, &y, &w);
      ok = emit_num(o, y - fdiv(y, 100) * 100, 2, '0');
      break;
    }
    case 'G': {
      long long y;
      int w;
      iso_week(tm, &y, &w);
      ok = emit_num(o, y, 1, '0');
      break;
    }
    case 'H':
      ok = emit_num(o, tm->tm_hour, 2, '0');
      break;
    case 'I':
      ok = emit_num(o, h12, 2, '0');
      break;
    case 'j':
      ok = emit_num(o, tm->tm_yday + 1, 3, '0');
      break;
    case 'm':
      ok = emit_num(o, tm->tm_mon + 1, 2, '0');
      break;
    case 'M':
      ok = emit_num(o, tm->tm_min, 2, '0');
      break;
    case 'n':
      ok = emit(o, "\n", 1);
      break;
    case 'p':
      ok = emit_str(o, tm->tm_hour >= 12 ? "PM" : "AM");
      break;
    case 'r':
      ok = fmt(o, "%I:%M:%S %p", tm);
      break;
    case 'R':
      ok = fmt(o, "%H:%M", tm);
      break;
    case 'S':
      ok = emit_num(o, tm->tm_sec, 2, '0');
      break;
    case 't':
      ok = emit(o, "\t", 1);
      break;
    case 'T':
      ok = fmt(o, "%H:%M:%S", tm);
      break;
    case 'u':
      ok = emit_num(o, tm->tm_wday == 0 ? 7 : tm->tm_wday, 1, '0');
      break;
    case 'U':
      ok = emit_num(o, (tm->tm_yday + 7 - tm->tm_wday) / 7, 2, '0');
      break;
    case 'V': {
      long long y;
      int w;
      iso_week(tm, &y, &w);
      ok = emit_num(o, w, 2, '0');
      break;
    }
    case 'w':
      ok = emit_num(o, tm->tm_wday, 1, '0');
      break;
    case 'W':
      ok = emit_num(o, (tm->tm_yday + 7 - (tm->tm_wday + 6) % 7) / 7, 2, '0');
      break;
    case 'x':
      ok = fmt(o, "%m/%d/%y", tm);
      break;
    case 'X':
      ok = fmt(o, "%H:%M:%S", tm);
      break;
    case 'y':
      ok = emit_num(o, year - fdiv(year, 100) * 100, 2, '0');
      break;
    case 'Y':
      ok = emit_num(o, year, 1, '0');
      break;
    case 'z':
      ok = emit_str(o, "+0000");
      break;
    case 'Z':
      ok = emit_str(o, "UTC");
      break;
    case '%':
      ok = emit(o, "%", 1);
      break;
    case '\0':
      return emit(o, "%", 1); /* dangling '%' at the end */
    default: {                /* unknown: copy it unchanged */
      char tmp[2] = {'%', *f};
      ok = emit(o, tmp, 2);
    }
    }
    if (!ok)
      return 0;
  }
  return 1;
}

size_t strftime(char *restrict s, size_t maxsize, const char *restrict format,
                const struct tm *restrict tm) {
  if (maxsize == 0)
    return 0;
  sink_t o = {.p = s, .end = s + maxsize - 1};
  if (!fmt(&o, format, tm)) {
    s[0] = '\0'; /* contents are indeterminate on overflow; keep it tidy */
    return 0;
  }
  *o.p = '\0';
  return (size_t)(o.p - s);
}

double difftime(time_t time1, time_t time0) { return (double)(time1 - time0); }
