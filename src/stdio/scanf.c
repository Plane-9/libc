#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
  FILE *f;
  const char *str;
  int n;
} in_t;

static int rd(in_t *s) {
  int c;
  if (s->str)
    c = *s->str ? (unsigned char)*s->str++ : EOF;
  else
    c = fgetc(s->f);
  if (c != EOF)
    s->n++;
  return c;
}

static void unrd(in_t *s, int c) {
  if (c == EOF)
    return;
  if (s->str)
    s->str--;
  else
    ungetc(c, s->f);
  s->n--;
}

static int is_space(int c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

static int digit_val(int c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return 99;
}

#define NEXT() (w > 0 ? (w--, rd(s)) : EOF)

static int scan_int(in_t *s, int base, int w, uintmax_t *out, int *neg) {
  uintmax_t v = 0;
  int any = 0;
  *neg = 0;

  int c = NEXT();
  if (c == EOF)
    return -1;
  if (c == '+' || c == '-') {
    *neg = (c == '-');
    c = NEXT();
  }
  if ((base == 0 || base == 16) && c == '0') {
    any = 1;
    c = NEXT();
    if (c == 'x' || c == 'X') {
      base = 16;
      any = 0; /* "0x" must be followed by a digit */
      c = NEXT();
    } else if (base == 0) {
      base = 8;
    }
  } else if (base == 0) {
    base = 10;
  }

  for (; c != EOF; c = NEXT()) {
    int d = digit_val(c);
    if (d >= base)
      break;
    v = v * (unsigned)base + (unsigned)d;
    any = 1;
  }
  unrd(s, c);

  if (!any)
    return 0;
  *out = v;
  return 1;
}

static int do_scan(in_t *s, const char *fmt, va_list ap) {
  int done = 0;

  while (*fmt) {
    if (is_space(*fmt)) { /* any whitespace in the format skips all input
                             whitespace */
      while (is_space(*fmt))
        fmt++;
      int c;
      while ((c = rd(s)) != EOF && is_space(c)) {
      }
      unrd(s, c);
      continue;
    }
    if (*fmt != '%') {
      int c = rd(s);
      if (c == EOF)
        goto input_fail;
      if (c != (unsigned char)*fmt) {
        unrd(s, c);
        goto match_fail;
      }
      fmt++;
      continue;
    }
    fmt++;

    int suppress = 0;
    if (*fmt == '*') {
      suppress = 1;
      fmt++;
    }

    int width = 0;
    while (*fmt >= '0' && *fmt <= '9') {
      if (width < 100000000)
        width = width * 10 + (*fmt - '0');
      fmt++;
    }

    enum { L_NONE, L_HH, L_H, L_L, L_LL, L_J, L_Z, L_T } len = L_NONE;
    switch (*fmt) {
    case 'h':
      fmt++;
      if (*fmt == 'h') {
        len = L_HH;
        fmt++;
      } else
        len = L_H;
      break;
    case 'l':
      fmt++;
      if (*fmt == 'l') {
        len = L_LL;
        fmt++;
      } else
        len = L_L;
      break;
    case 'j':
      len = L_J;
      fmt++;
      break;
    case 'z':
      len = L_Z;
      fmt++;
      break;
    case 't':
      len = L_T;
      fmt++;
      break;
    }

    char conv = *fmt;
    if (!conv)
      goto match_fail;
    fmt++;

    /* Most conversions skip leading whitespace; %c, %[ and %n do not. */
    if (conv != 'c' && conv != '[' && conv != 'n') {
      int c;
      while ((c = rd(s)) != EOF && is_space(c)) {
      }
      if (c == EOF)
        goto input_fail;
      unrd(s, c);
    }

    switch (conv) {
    case '%': {
      int c = rd(s);
      if (c != '%') {
        unrd(s, c);
        goto match_fail;
      }
      break;
    }

    case 'd':
    case 'i':
    case 'u':
    case 'o':
    case 'x':
    case 'X':
    case 'p': {
      int base = conv == 'i'                                   ? 0
                 : conv == 'o'                                 ? 8
                 : (conv == 'x' || conv == 'X' || conv == 'p') ? 16
                                                               : 10;
      uintmax_t v;
      int neg;
      int r = scan_int(s, base, width ? width : INT_MAX, &v, &neg);
      if (r < 0)
        goto input_fail;
      if (r == 0)
        goto match_fail;
      if (suppress)
        break;

      uintmax_t val = neg ? (uintmax_t)0 - v : v;
      if (conv == 'p') {
        *va_arg(ap, void **) = (void *)(uintptr_t)val;
      } else {
        switch (len) {
        case L_HH:
          *va_arg(ap, unsigned char *) = (unsigned char)val;
          break;
        case L_H:
          *va_arg(ap, unsigned short *) = (unsigned short)val;
          break;
        case L_L:
          *va_arg(ap, unsigned long *) = (unsigned long)val;
          break;
        case L_LL:
          *va_arg(ap, unsigned long long *) = (unsigned long long)val;
          break;
        case L_J:
          *va_arg(ap, uintmax_t *) = val;
          break;
        case L_Z:
        case L_T:
          *va_arg(ap, size_t *) = (size_t)val;
          break;
        default:
          *va_arg(ap, unsigned *) = (unsigned)val;
          break;
        }
      }
      done++;
      break;
    }

    case 'c': {
      int w = width ? width : 1;
      char *dst = suppress ? NULL : va_arg(ap, char *);
      for (int i = 0; i < w; i++) {
        int c = rd(s);
        if (c == EOF) {
          if (i == 0)
            goto input_fail;
          goto match_fail;
        }
        if (dst)
          dst[i] = (char)c;
      }
      if (!suppress)
        done++;
      break;
    }

    case 's': {
      int w = width ? width : INT_MAX;
      char *dst = suppress ? NULL : va_arg(ap, char *);
      size_t n = 0;
      while (w > 0) {
        int c = rd(s);
        if (c == EOF)
          break;
        if (is_space(c)) {
          unrd(s, c);
          break;
        }
        if (dst)
          dst[n] = (char)c;
        n++;
        w--;
      }
      if (dst)
        dst[n] = '\0';
      if (!suppress)
        done++;
      break;
    }

    case '[': {
      unsigned char set[256] = {0};
      int inv = 0;
      if (*fmt == '^') {
        inv = 1;
        fmt++;
      }
      if (*fmt == ']') {
        set[(unsigned char)']'] = 1;
        fmt++;
      }
      while (*fmt && *fmt != ']') {
        if (fmt[1] == '-' && fmt[2] && fmt[2] != ']') {
          for (int ch = (unsigned char)fmt[0]; ch <= (unsigned char)fmt[2];
               ch++)
            set[ch] = 1;
          fmt += 3;
        } else {
          set[(unsigned char)*fmt++] = 1;
        }
      }
      if (*fmt != ']')
        goto match_fail;
      fmt++;

      int w = width ? width : INT_MAX;
      char *dst = suppress ? NULL : va_arg(ap, char *);
      size_t n = 0;
      int hit_eof = 0;
      while (w > 0) {
        int c = rd(s);
        if (c == EOF) {
          hit_eof = 1;
          break;
        }
        if ((set[c] != 0) == inv) {
          unrd(s, c);
          break;
        }
        if (dst)
          dst[n] = (char)c;
        n++;
        w--;
      }
      if (n == 0) {
        if (hit_eof)
          goto input_fail;
        goto match_fail;
      }
      if (dst)
        dst[n] = '\0';
      if (!suppress)
        done++;
      break;
    }

    case 'n':
      if (!suppress) {
        switch (len) {
        case L_HH:
          *va_arg(ap, signed char *) = (signed char)s->n;
          break;
        case L_H:
          *va_arg(ap, short *) = (short)s->n;
          break;
        case L_L:
          *va_arg(ap, long *) = s->n;
          break;
        case L_LL:
          *va_arg(ap, long long *) = s->n;
          break;
        case L_J:
          *va_arg(ap, intmax_t *) = s->n;
          break;
        case L_Z:
          *va_arg(ap, size_t *) = (size_t)s->n;
          break;
        case L_T:
          *va_arg(ap, ptrdiff_t *) = s->n;
          break;
        default:
          *va_arg(ap, int *) = s->n;
          break;
        }
      }
      break;

    default:
      goto match_fail;
    }
  }
  return done;

input_fail:
  return done ? done : EOF;
match_fail:
  return done;
}

int vfscanf(FILE *restrict f, const char *restrict fmt, va_list ap) {
  in_t in = {.f = f};
  flockfile(f);
  int r = do_scan(&in, fmt, ap);
  funlockfile(f);
  return r;
}

int vsscanf(const char *restrict str, const char *restrict fmt, va_list ap) {
  in_t in = {.str = str};
  return do_scan(&in, fmt, ap);
}

int scanf(const char *restrict fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vfscanf(stdin, fmt, ap);
  va_end(ap);
  return r;
}

int fscanf(FILE *restrict f, const char *restrict fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vfscanf(f, fmt, ap);
  va_end(ap);
  return r;
}
