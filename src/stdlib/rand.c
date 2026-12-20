#include "internal/syscall.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

static uint64_t state;
static int seeded;

static uint64_t next64(void) {
  uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

static void seed_from_device(void) {
  uint64_t s = 0;
  int ok = 0;
  int saved = errno;
  int64_t fd = __open("/dev/random", __OPEN_FLAG_READ);
  if (fd >= 0) {
    size_t got = 0;
    while (got < sizeof s) {
      int64_t n = __read((uint32_t)fd, (char *)&s + got, sizeof s - got,
                         __CURRENT_OFFSET);
      if (n < 0 && errno == EINTR)
        continue;
      if (n <= 0)
        break;
      got += (size_t)n;
    }
    ok = (got == sizeof s);
    __close((uint32_t)fd);
  }
  errno = saved;
  state = ok ? s : 1;
  seeded = 1;
}

void srand(unsigned seed) {
  state = seed;
  seeded = 1;
}

int rand(void) {
  if (!seeded)
    seed_from_device();
  return (int)(next64() >> 33);
}
