#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

static char *narrow_number(const wchar_t *s) {
  size_t n = 0;
  while (iswspace((wint_t)s[n]))
    n++;
  if (s[n] == L'+' || s[n] == L'-')
    n++;
  while (iswalnum((wint_t)s[n]))
    n++;

  char *out = malloc(n + 1);
  if (!out)
    return NULL;
  for (size_t i = 0; i < n; i++)
    out[i] = (char)s[i];
  out[n] = '\0';
  return out;
}

#define WIDE_STRTO(type, name, narrow)                                         \
  type name(const wchar_t *restrict s, wchar_t **restrict end, int base) {     \
    char *text = narrow_number(s), *stop;                                      \
    if (!text) {                                                               \
      if (end)                                                                 \
        *end = (wchar_t *)s;                                                   \
      return 0;                                                                \
    }                                                                          \
    stop = text;                                                               \
    type value = narrow(text, &stop, base);                                    \
    if (end)                                                                   \
      *end = (wchar_t *)s + (stop - text);                                     \
    int saved = errno;                                                         \
    free(text);                                                                \
    errno = saved;                                                             \
    return value;                                                              \
  }

WIDE_STRTO(long, wcstol, strtol)
WIDE_STRTO(long long, wcstoll, strtoll)
WIDE_STRTO(unsigned long, wcstoul, strtoul)
WIDE_STRTO(unsigned long long, wcstoull, strtoull)

size_t wcsftime(wchar_t *restrict s, size_t max, const wchar_t *restrict format,
                const struct tm *restrict tm) {
  size_t flen = wcstombs(NULL, format, 0);
  if (flen == (size_t)-1 || !max)
    return 0;
  char *narrow = malloc(flen + 1), *out = malloc(max);
  size_t n = 0;
  if (narrow && out) {
    wcstombs(narrow, format, flen + 1);
    n = strftime(out, max, narrow, tm);
    if (n || !flen) {
      for (size_t i = 0; i < n; i++)
        s[i] = (unsigned char)out[i];
      s[n] = 0;
    }
  }
  free(narrow);
  free(out);
  return n;
}
