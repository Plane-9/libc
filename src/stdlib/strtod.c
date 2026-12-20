#include <errno.h>
#include <float.h>
#include <stdlib.h>

/* Accurate to about an ulp; not guaranteed to be correctly rounded. */

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static int digit(int c, int base) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (base == 16 && lower(c) >= 'a' && lower(c) <= 'f')
    return lower(c) - 'a' + 10;
  return -1;
}

/* Length of `word` if `s` starts with it, ignoring case, else 0. */
static int prefix(const char *s, const char *word) {
  int n = 0;
  for (; word[n]; n++)
    if (lower((unsigned char)s[n]) != word[n])
      return 0;
  return n;
}

long double strtold(const char *restrict nptr, char **restrict end) {
  const char *s = nptr;
  if (end)
    *end = (char *)nptr;
  while (*s == ' ' || (*s >= '\t' && *s <= '\r'))
    s++;
  int neg = *s == '-';
  if (*s == '+' || *s == '-')
    s++;

  int n;
  if ((n = prefix(s, "infinity")) || (n = prefix(s, "inf"))) {
    if (end)
      *end = (char *)s + n;
    return neg ? -__builtin_infl() : __builtin_infl();
  }
  if ((n = prefix(s, "nan"))) {
    s += n;
    if (*s == '(') {
      const char *p = s + 1;
      while (digit((unsigned char)*p, 10) >= 0 || *p == '_' ||
             (lower(*p) >= 'a' && lower(*p) <= 'z'))
        p++;
      if (*p == ')')
        s = p + 1;
    }
    if (end)
      *end = (char *)s;
    return neg ? -__builtin_nanl("") : __builtin_nanl("");
  }

  int base = 10;
  if (s[0] == '0' && lower(s[1]) == 'x' &&
      (digit((unsigned char)s[2], 16) >= 0 ||
       (s[2] == '.' && digit((unsigned char)s[3], 16) >= 0))) {
    base = 16;
    s += 2;
  }

  unsigned long long mant = 0;
  long exp = 0; /* in digits of `base` */
  int seen = 0, point = 0;
  for (;; s++) {
    if (*s == '.' && !point) {
      point = 1;
      continue;
    }
    int d = digit((unsigned char)*s, base);
    if (d < 0)
      break;
    seen = 1;
    if (mant <= (~0ULL - 15) / (unsigned)base) {
      mant = mant * (unsigned)base + (unsigned)d;
      if (point)
        exp--;
    } else if (!point) {
      exp++; /* digit dropped */
    }
  }
  if (!seen)
    return 0;
  if (base == 16)
    exp *= 4; /* now a power of two */

  if (lower(*s) == (base == 16 ? 'p' : 'e')) {
    const char *p = s + 1;
    int eneg = *p == '-';
    if (*p == '+' || *p == '-')
      p++;
    if (digit((unsigned char)*p, 10) >= 0) {
      long e = 0;
      for (; digit((unsigned char)*p, 10) >= 0; p++)
        if (e < 1000000)
          e = e * 10 + (*p - '0');
      exp += eneg ? -e : e;
      s = p;
    }
  }
  if (end)
    *end = (char *)s;

  long double v = (long double)mant;
  if (mant) {
    long double step = base == 16 ? 2 : 10;
    unsigned long e = exp < 0 ? (unsigned long)-exp : (unsigned long)exp;
    if (e > 100000)
      e = 100000;
    long double scale = 1;
    for (; e; e >>= 1, step *= step)
      if (e & 1)
        scale *= step;
    v = exp < 0 ? v / scale : v * scale;
    if (v == 0 || v > LDBL_MAX)
      errno = ERANGE;
  }
  return neg ? -v : v;
}

double strtod(const char *restrict s, char **restrict end) {
  long double v = strtold(s, end);
  double r = (double)v;
  if (v != 0 && !__builtin_isinf(v) && (r == 0 || __builtin_isinf(r)))
    errno = ERANGE;
  return r;
}

float strtof(const char *restrict s, char **restrict end) {
  long double v = strtold(s, end);
  float r = (float)v;
  if (v != 0 && !__builtin_isinf(v) && (r == 0 || __builtin_isinf(r)))
    errno = ERANGE;
  return r;
}

double atof(const char *s) { return strtod(s, NULL); }
