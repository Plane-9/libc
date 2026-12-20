#include <errno.h>
#include <stdlib.h>
#include <wchar.h>

wint_t btowc(int c) { return c == EOF ? WEOF : (wint_t)(unsigned char)c; }
int wctob(wint_t c) { return c <= 255 ? (int)c : EOF; }
int mbsinit(const mbstate_t *ps) {
  (void)ps;
  return 1;
}

size_t mbrtowc(wchar_t *restrict pwc, const char *restrict s, size_t n,
               mbstate_t *restrict ps) {
  (void)ps;
  if (!s)
    return 0;
  if (!n)
    return (size_t)-2;
  if (pwc)
    *pwc = (unsigned char)*s;
  return *s != '\0';
}

size_t mbrlen(const char *restrict s, size_t n, mbstate_t *restrict ps) {
  return mbrtowc(NULL, s, n, ps);
}

size_t wcrtomb(char *restrict s, wchar_t wc, mbstate_t *restrict ps) {
  (void)ps;
  if (!s)
    return 1;
  if (wc < 0 || wc > 255) {
    errno = EILSEQ;
    return (size_t)-1;
  }
  *s = (char)wc;
  return 1;
}

size_t mbsrtowcs(wchar_t *restrict dest, const char **restrict src, size_t len,
                 mbstate_t *restrict ps) {
  (void)ps;
  const unsigned char *s = (const unsigned char *)*src;
  size_t i = 0;
  for (; !dest || i < len; i++) {
    if (dest)
      dest[i] = s[i];
    if (!s[i]) {
      if (dest)
        *src = NULL;
      return i;
    }
  }
  *src += i;
  return i;
}

size_t wcsrtombs(char *restrict dest, const wchar_t **restrict src, size_t len,
                 mbstate_t *restrict ps) {
  const wchar_t *s = *src;
  size_t i = 0;
  for (; !dest || i < len; i++) {
    char c;
    if (wcrtomb(&c, s[i], ps) == (size_t)-1) {
      if (dest)
        *src = s + i;
      return (size_t)-1;
    }
    if (dest)
      dest[i] = c;
    if (!c) {
      if (dest)
        *src = NULL;
      return i;
    }
  }
  *src += i;
  return i;
}

int mbtowc(wchar_t *restrict pwc, const char *restrict s, size_t n) {
  if (!s)
    return 0;
  if (!n) {
    errno = EILSEQ;
    return -1;
  }
  return (int)mbrtowc(pwc, s, n, NULL);
}

int mblen(const char *s, size_t n) { return mbtowc(NULL, s, n); }

int wctomb(char *s, wchar_t wc) { return s ? (int)wcrtomb(s, wc, NULL) : 0; }

size_t mbstowcs(wchar_t *restrict dest, const char *restrict src, size_t n) {
  const char *s = src;
  return mbsrtowcs(dest, &s, n, NULL);
}

size_t wcstombs(char *restrict dest, const wchar_t *restrict src, size_t n) {
  const wchar_t *s = src;
  return wcsrtombs(dest, &s, n, NULL);
}
