#include "internal/syscall.h"
#include <errno.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* ---------- sleeping ---------- */

unsigned int sleep(unsigned int seconds) {
  struct timespec start = {0}, now = {0};
  int saved = errno;
  int timed = timespec_get(&start, TIME_UTC);
  errno = saved;

  if (__sleep((uint64_t)seconds * 1000) >= 0)
    return 0;

  /* Interrupted by a note: report the whole seconds left. */
  int err = errno;
  unsigned int left = seconds;
  if (timed && timespec_get(&now, TIME_UTC)) {
    time_t passed = now.tv_sec - start.tv_sec;
    left = passed >= (time_t)seconds ? 0 : seconds - (unsigned)passed;
  }
  errno = err;
  return left;
}

int usleep(useconds_t usec) {
  return __sleep(((uint64_t)usec + 999) / 1000) < 0 ? -1 : 0;
}

int pause(void) {
  while (__sleep(1000 * 60 * 60) >= 0)
    ;
  return -1;
}

/* The kernel has no timers, so no alarm is ever scheduled. */
unsigned int alarm(unsigned int seconds) {
  (void)seconds;
  errno = ENOSYS;
  return 0;
}

useconds_t ualarm(useconds_t usec, useconds_t interval) {
  (void)usec, (void)interval;
  errno = ENOSYS;
  return 0;
}

int nice(int inc) {
  (void)inc;
  errno = ENOSYS;
  return -1;
}

/* ---------- heap ---------- */

int brk(void *addr) {
  void *got = __brk(addr);
  if (got == (void *)-1 || got != addr) {
    errno = ENOMEM;
    return -1;
  }
  return 0;
}

void *sbrk(intptr_t increment) {
  char *cur = __brk(NULL);
  if (cur == (void *)-1)
    return cur;
  if (increment && brk(cur + increment) < 0)
    return (void *)-1;
  return cur;
}

/* ---------- configuration ---------- */

#define OPEN_MAX 1024

int getdtablesize(void) { return OPEN_MAX; }

long sysconf(int name) {
  switch (name) {
  case _SC_ARG_MAX:
    return 32 * 1024; /* half of the initial stack */
  case _SC_CLK_TCK:
    return 100;
  case _SC_NGROUPS_MAX:
    return 64;
  case _SC_OPEN_MAX:
    return OPEN_MAX;
  case _SC_PAGESIZE:
    return 4096;
  case _SC_VERSION:
    return _POSIX_VERSION;
  default:
    errno = EINVAL;
    return -1;
  }
}

static long path_limit(int name) {
  switch (name) {
  case _PC_LINK_MAX:
    return 1;
  case _PC_NAME_MAX:
    return __NAME_MAX;
  case _PC_PATH_MAX:
    return __PATH_MAX;
  case _PC_PIPE_BUF:
    return 512;
  default:
    errno = EINVAL;
    return -1;
  }
}

long pathconf(const char *path, int name) {
  return access(path, F_OK) < 0 ? -1 : path_limit(name);
}

long fpathconf(int fd, int name) {
  __stat_t st;
  if (__fstat((uint32_t)fd, &st) < 0 && errno == EBADF)
    return -1;
  return path_limit(name);
}

size_t confstr(int name, char *buf, size_t len) {
  if (name != _CS_PATH) {
    errno = EINVAL;
    return 0;
  }
  static const char path[] = "/bin";
  if (buf && len) {
    size_t n = len < sizeof path ? len - 1 : sizeof path - 1;
    memcpy(buf, path, n);
    buf[n] = '\0';
  }
  return sizeof path;
}

long gethostid(void) { return 0; }

/* ---------- bytes and encryption ---------- */

void swab(const void *src, void *dest, ssize_t n) {
  const char *s = src;
  char *d = dest;
  for (ssize_t i = 0; i + 1 < n; i += 2) {
    char a = s[i], b = s[i + 1];
    d[i] = b;
    d[i + 1] = a;
  }
}

/* DES is obsolete and not provided. */
char *crypt(const char *key, const char *salt) {
  (void)key, (void)salt;
  errno = ENOSYS;
  return NULL;
}

void encrypt(char block[64], int edflag) {
  (void)block, (void)edflag;
  errno = ENOSYS;
}

/* ---------- host name ---------- */

/* The kernel has no host name, so it comes from /etc/hostname if present. */
int gethostname(char *name, size_t len) {
  char buf[256] = "";
  int saved = errno;
  int64_t fd = __open("/etc/hostname", __OPEN_FLAG_READ);
  if (fd >= 0) {
    int64_t n = __read((uint32_t)fd, buf, sizeof buf - 1, __CURRENT_OFFSET);
    buf[n > 0 ? n : 0] = '\0';
    __close((uint32_t)fd);
    buf[strcspn(buf, "\n")] = '\0';
  }
  errno = saved;

  const char *host = buf[0] ? buf : "plane9";
  size_t need = strlen(host) + 1;
  memcpy(name, host, need < len ? need : len);
  if (need > len) {
    errno = ENAMETOOLONG;
    return -1;
  }
  return 0;
}
