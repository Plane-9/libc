#include <errno.h>
#include <limits.h>
#include <stdlib.h>

_Static_assert(sizeof(long) == sizeof(long long), "assumes LP64");

static int is_space(int c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

static int digit(int c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'z')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'Z')
    return c - 'A' + 10;
  return 99;
}

static unsigned long long parse(const char *nptr, char **endptr, int base,
                                int *neg, int *ovf) {
  const char *s = nptr;
  unsigned long long v = 0;
  *neg = *ovf = 0;
  if (endptr)
    *endptr = (char *)nptr;

  if (base != 0 && (base < 2 || base > 36)) {
    errno = EINVAL;
    return 0;
  }
  while (is_space((unsigned char)*s))
    s++;
  if (*s == '+' || *s == '-')
    *neg = (*s++ == '-');

  /* "0x" is a prefix only if a hex digit follows, otherwise parse the "0". */
  if ((base == 0 || base == 16) && s[0] == '0' &&
      (s[1] == 'x' || s[1] == 'X') && digit((unsigned char)s[2]) < 16) {
    s += 2;
    base = 16;
  } else if (base == 0) {
    base = (s[0] == '0') ? 8 : 10;
  }

  const char *start = s;
  for (;; s++) {
    int d = digit((unsigned char)*s);
    if (d >= base)
      break;
    if (!*ovf) {
      if (v > (ULLONG_MAX - (unsigned)d) / (unsigned)base)
        *ovf = 1;
      else
        v = v * (unsigned)base + (unsigned)d;
    }
  }
  if (s == start)
    return 0;
  if (endptr)
    *endptr = (char *)s;
  return v;
}

unsigned long long strtoull(const char *restrict s, char **restrict end,
                            int base) {
  int neg, ovf;
  unsigned long long v = parse(s, end, base, &neg, &ovf);
  if (ovf) {
    errno = ERANGE;
    return ULLONG_MAX;
  }
  return neg ? 0ULL - v : v;
}

long long strtoll(const char *restrict s, char **restrict end, int base) {
  int neg, ovf;
  unsigned long long v = parse(s, end, base, &neg, &ovf);
  if (ovf || (!neg && v > (unsigned long long)LLONG_MAX) ||
      (neg && v > (unsigned long long)LLONG_MAX + 1)) {
    errno = ERANGE;
    return neg ? LLONG_MIN : LLONG_MAX;
  }
  return neg ? (long long)(0ULL - v) : (long long)v;
}

long strtol(const char *restrict s, char **restrict end, int base) {
  return (long)strtoll(s, end, base);
}

unsigned long strtoul(const char *restrict s, char **restrict end, int base) {
  return (unsigned long)strtoull(s, end, base);
}

int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }
long long atoll(const char *s) { return strtoll(s, NULL, 10); }
