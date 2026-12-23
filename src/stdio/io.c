#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int fputs(const char *restrict s, FILE *restrict f) {
  size_t n = strlen(s);
  return fwrite(s, 1, n, f) == n ? 0 : EOF;
}

int puts(const char *s) {
  flockfile(stdout);
  int r = fputs(s, stdout) == EOF || fputc('\n', stdout) == EOF ? EOF : 0;
  funlockfile(stdout);
  return r;
}

int putc(int c, FILE *f) { return fputc(c, f); }
int putchar(int c) { return fputc(c, stdout); }
int getc(FILE *f) { return fgetc(f); }
int getchar(void) { return fgetc(stdin); }

static char *gets_locked(char *restrict s, int n, FILE *restrict f) {
  if (n < 1)
    return NULL;
  int i = 0;
  while (i < n - 1) {
    int c = fgetc(f);
    if (c == EOF) {
      if (i == 0 || ferror(f))
        return NULL;
      break;
    }
    s[i++] = (char)c;
    if (c == '\n')
      break;
  }
  s[i] = '\0';
  return s;
}

char *fgets(char *restrict s, int n, FILE *restrict f) {
  flockfile(f);
  char *r = gets_locked(s, n, f);
  funlockfile(f);
  return r;
}

int vprintf(const char *restrict fmt, va_list ap) {
  return vfprintf(stdout, fmt, ap);
}

int vsprintf(char *restrict buf, const char *restrict fmt, va_list ap) {
  return vsnprintf(buf, SIZE_MAX, fmt, ap);
}

int sprintf(char *restrict buf, const char *restrict fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vsprintf(buf, fmt, ap);
  va_end(ap);
  return r;
}

int vscanf(const char *restrict fmt, va_list ap) {
  return vfscanf(stdin, fmt, ap);
}

int sscanf(const char *restrict s, const char *restrict fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vsscanf(s, fmt, ap);
  va_end(ap);
  return r;
}

void perror(const char *s) {
  int e = errno;
  flockfile(stderr);
  if (s && *s) {
    fputs(s, stderr);
    fputs(": ", stderr);
  }
  fputs(strerror(e), stderr);
  fputc('\n', stderr);
  funlockfile(stderr);
}
