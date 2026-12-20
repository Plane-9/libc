#include <stdlib.h>
#include <string.h>

extern char **environ;

char *getenv(const char *name) {
  if (!environ || !name || !*name)
    return NULL;
  size_t n = strlen(name);
  for (char **e = environ; *e; e++)
    if (strncmp(*e, name, n) == 0 && (*e)[n] == '=')
      return *e + n + 1;
  return NULL;
}

int abs(int n) { return n < 0 ? -n : n; }
long labs(long n) { return n < 0 ? -n : n; }
long long llabs(long long n) { return n < 0 ? -n : n; }

div_t div(int a, int b) { return (div_t){a / b, a % b}; }
ldiv_t ldiv(long a, long b) { return (ldiv_t){a / b, a % b}; }
lldiv_t lldiv(long long a, long long b) { return (lldiv_t){a / b, a % b}; }

/* ---- qsort not stable ---- */

typedef int (*cmp_t)(const void *, const void *);

static void swap(char *a, char *b, size_t n) {
  while (n--) {
    char t = *a;
    *a++ = *b;
    *b++ = t;
  }
}

static void sift(char *base, size_t size, size_t root, size_t n, cmp_t cmp) {
  for (;;) {
    size_t child = 2 * root + 1;
    if (child >= n)
      return;
    if (child + 1 < n &&
        cmp(base + child * size, base + (child + 1) * size) < 0)
      child++;
    if (cmp(base + root * size, base + child * size) >= 0)
      return;
    swap(base + root * size, base + child * size, size);
    root = child;
  }
}

void qsort(void *base, size_t n, size_t size, cmp_t cmp) {
  if (n < 2 || size == 0)
    return;
  char *b = base;
  for (size_t i = n / 2; i-- > 0;)
    sift(b, size, i, n, cmp);
  for (size_t end = n - 1; end > 0; end--) {
    swap(b, b + end * size, size);
    sift(b, size, 0, end, cmp);
  }
}

void *bsearch(const void *key, const void *base, size_t n, size_t size,
              cmp_t cmp) {
  const char *b = base;
  while (n) {
    size_t mid = n / 2;
    const char *p = b + mid * size;
    int c = cmp(key, p);
    if (c == 0)
      return (void *)p;
    if (c > 0) {
      b = p + size;
      n -= mid + 1;
    } else
      n = mid;
  }
  return NULL;
}
