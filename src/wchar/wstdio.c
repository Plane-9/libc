#include <errno.h>
#include <wchar.h>

wint_t fgetwc(FILE *f) {
  int c = fgetc(f);
  return c == EOF ? WEOF : (wint_t)c;
}

wint_t getwc(FILE *f) { return fgetwc(f); }
wint_t getwchar(void) { return fgetwc(stdin); }

wint_t fputwc(wchar_t c, FILE *f) {
  char byte;
  if (wcrtomb(&byte, c, NULL) == (size_t)-1)
    return WEOF;
  return fputc((unsigned char)byte, f) == EOF ? WEOF : (wint_t)c;
}

wint_t putwc(wchar_t c, FILE *f) { return fputwc(c, f); }
wint_t putwchar(wchar_t c) { return fputwc(c, stdout); }

wint_t ungetwc(wint_t c, FILE *f) {
  if (c > 255 || ungetc((int)c, f) == EOF)
    return WEOF;
  return c;
}

wchar_t *fgetws(wchar_t *restrict s, int n, FILE *restrict f) {
  if (n <= 0)
    return NULL;
  int i = 0;
  while (i < n - 1) {
    wint_t c = fgetwc(f);
    if (c == WEOF) {
      if (!i || ferror(f))
        return NULL;
      break;
    }
    s[i++] = (wchar_t)c;
    if (c == L'\n')
      break;
  }
  s[i] = 0;
  return s;
}

int fputws(const wchar_t *restrict s, FILE *restrict f) {
  for (; *s; s++)
    if (fputwc(*s, f) == WEOF)
      return -1;
  return 0;
}

int fwide(FILE *f, int mode) {
  (void)f, (void)mode;
  return 0;
}
