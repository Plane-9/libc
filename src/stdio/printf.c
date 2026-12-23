#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
  FILE *f;
  char *buf;
  size_t cap;
  int count;
  int err;
} out_t;

static void put(out_t *o, const char *s, size_t n) {
  if (o->err || n == 0)
    return;
  if (n > (size_t)(INT_MAX - o->count)) {
    errno = EOVERFLOW;
    o->err = 1;
    return;
  }
  if (o->f) {
    if (fwrite(s, 1, n, o->f) != n) {
      o->err = 1;
      return;
    }
  } else if (o->cap) {
    size_t pos = (size_t)o->count;
    for (size_t i = 0; i < n && pos + i < o->cap - 1; i++)
      o->buf[pos + i] = s[i];
  }
  o->count += (int)n;
}

static void pad(out_t *o, char c, size_t n) {
  char chunk[32];
  memset(chunk, c, sizeof chunk);
  while (n && !o->err) {
    size_t k = n < sizeof chunk ? n : sizeof chunk;
    put(o, chunk, k);
    n -= k;
  }
}

enum { L_NONE, L_HH, L_H, L_L, L_LL, L_J, L_Z, L_T };

static int format(out_t *o, const char *fmt, va_list ap) {
  while (*fmt && !o->err) {
    if (*fmt != '%') {
      const char *s = fmt;
      while (*fmt && *fmt != '%')
        fmt++;
      put(o, s, (size_t)(fmt - s));
      continue;
    }
    fmt++; /* skip '%' */

    /* flags */
    int left = 0, plus = 0, space = 0, alt = 0, zero = 0;
    for (int more = 1; more;) {
      switch (*fmt) {
      case '-':
        left = 1;
        fmt++;
        break;
      case '+':
        plus = 1;
        fmt++;
        break;
      case ' ':
        space = 1;
        fmt++;
        break;
      case '#':
        alt = 1;
        fmt++;
        break;
      case '0':
        zero = 1;
        fmt++;
        break;
      default:
        more = 0;
      }
    }

    /* width */
    int width = 0;
    if (*fmt == '*') {
      width = va_arg(ap, int);
      fmt++;
      if (width < 0) {
        left = 1;
        width = width == INT_MIN ? INT_MAX : -width;
      }
    } else {
      while (*fmt >= '0' && *fmt <= '9') {
        if (width < 100000000)
          width = width * 10 + (*fmt - '0');
        fmt++;
      }
    }

    /* precision (-1 = none) */
    int prec = -1;
    if (*fmt == '.') {
      fmt++;
      prec = 0;
      if (*fmt == '*') {
        prec = va_arg(ap, int);
        fmt++; /* negative precision means "none" */
      } else {
        while (*fmt >= '0' && *fmt <= '9') {
          if (prec < 100000000)
            prec = prec * 10 + (*fmt - '0');
          fmt++;
        }
      }
    }

    /* length modifier */
    int len = L_NONE;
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

    char c = *fmt;
    if (!c)
      break; /* dangling '%' at end of string */
    fmt++;

    switch (c) {
    case '%':
      put(o, "%", 1);
      break;

    case 'c': {
      char ch = (char)va_arg(ap, int);
      size_t w = width > 1 ? (size_t)width - 1 : 0;
      if (!left)
        pad(o, ' ', w);
      put(o, &ch, 1);
      if (left)
        pad(o, ' ', w);
      break;
    }

    case 's': {
      const char *s = va_arg(ap, const char *);
      if (!s)
        s = "(null)";
      size_t n = 0;
      while ((prec < 0 || n < (size_t)prec) && s[n])
        n++;
      size_t w = (size_t)width > n ? (size_t)width - n : 0;
      if (!left)
        pad(o, ' ', w);
      put(o, s, n);
      if (left)
        pad(o, ' ', w);
      break;
    }

    case 'n': {
      int cnt = o->count;
      switch (len) {
      case L_HH:
        *va_arg(ap, signed char *) = (signed char)cnt;
        break;
      case L_H:
        *va_arg(ap, short *) = (short)cnt;
        break;
      case L_L:
        *va_arg(ap, long *) = cnt;
        break;
      case L_LL:
        *va_arg(ap, long long *) = cnt;
        break;
      case L_J:
        *va_arg(ap, intmax_t *) = cnt;
        break;
      case L_Z:
        *va_arg(ap, size_t *) = (size_t)cnt;
        break;
      case L_T:
        *va_arg(ap, ptrdiff_t *) = cnt;
        break;
      default:
        *va_arg(ap, int *) = cnt;
        break;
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
      int is_signed = (c == 'd' || c == 'i');
      int base = (c == 'o') ? 8 : (c == 'x' || c == 'X' || c == 'p') ? 16 : 10;
      int upper = (c == 'X');
      uintmax_t v;
      int neg = 0;

      if (c == 'p') {
        v = (uintptr_t)va_arg(ap, void *);
        alt = 1;
      } else if (is_signed) {
        intmax_t sv;
        switch (len) {
        case L_HH:
          sv = (signed char)va_arg(ap, int);
          break;
        case L_H:
          sv = (short)va_arg(ap, int);
          break;
        case L_L:
          sv = va_arg(ap, long);
          break;
        case L_LL:
          sv = va_arg(ap, long long);
          break;
        case L_J:
          sv = va_arg(ap, intmax_t);
          break;
        case L_Z:
        case L_T:
          sv = va_arg(ap, ptrdiff_t);
          break;
        default:
          sv = va_arg(ap, int);
          break;
        }
        neg = sv < 0;
        v = neg ? (uintmax_t)0 - (uintmax_t)sv : (uintmax_t)sv;
      } else {
        switch (len) {
        case L_HH:
          v = (unsigned char)va_arg(ap, unsigned);
          break;
        case L_H:
          v = (unsigned short)va_arg(ap, unsigned);
          break;
        case L_L:
          v = va_arg(ap, unsigned long);
          break;
        case L_LL:
          v = va_arg(ap, unsigned long long);
          break;
        case L_J:
          v = va_arg(ap, uintmax_t);
          break;
        case L_Z:
        case L_T:
          v = va_arg(ap, size_t);
          break;
        default:
          v = va_arg(ap, unsigned);
          break;
        }
      }

      /* digits, written backwards */
      char tmp[sizeof(uintmax_t) * 3 + 1];
      char *end = tmp + sizeof tmp, *p = end;
      const char *dig = upper ? "0123456789ABCDEF" : "0123456789abcdef";
      uintmax_t t = v;
      do {
        *--p = dig[t % (unsigned)base];
        t /= (unsigned)base;
      } while (t);
      size_t nd = (size_t)(end - p);
      if (prec == 0 && v == 0) /* "%.0d" of 0 prints nothing */
        nd = 0;

      if (prec >= 0)
        zero = 0; /* '0' flag is ignored when a precision is given */

      size_t zeros = (prec > 0 && nd < (size_t)prec) ? (size_t)prec - nd : 0;
      if (base == 8 && alt && zeros == 0 && !(nd && *p == '0'))
        zeros = 1; /* '#' with %o forces a leading zero */

      char prefix[2];
      size_t pl = 0;
      if (is_signed) {
        if (neg)
          prefix[pl++] = '-';
        else if (plus)
          prefix[pl++] = '+';
        else if (space)
          prefix[pl++] = ' ';
      } else if (base == 16 && alt && (v != 0 || c == 'p')) {
        prefix[pl++] = '0';
        prefix[pl++] = upper ? 'X' : 'x';
      }

      size_t total = pl + zeros + nd;
      if (zero && !left && (size_t)width > total)
        zeros += (size_t)width - total;
      total = pl + zeros + nd;
      size_t w = (size_t)width > total ? (size_t)width - total : 0;

      if (!left)
        pad(o, ' ', w);
      put(o, prefix, pl);
      pad(o, '0', zeros);
      put(o, p, nd);
      if (left)
        pad(o, ' ', w);
      break;
    }

    default: /* unknown conversion: print it literally */
      put(o, "%", 1);
      put(o, &c, 1);
      break;
    }
  }
  return o->err ? -1 : o->count;
}

int vfprintf(FILE *restrict stream, const char *restrict fmt, va_list ap) {
  out_t o = {.f = stream};
  flockfile(stream);
  int r = format(&o, fmt, ap);
  funlockfile(stream);
  return r;
}

int vsnprintf(char *restrict buf, size_t size, const char *restrict fmt,
              va_list ap) {
  out_t o = {.buf = buf, .cap = size};
  int r = format(&o, fmt, ap);
  if (size) {
    size_t at = (r < 0 || (size_t)o.count >= size) ? size - 1 : (size_t)o.count;
    buf[at] = '\0';
  }
  return r;
}

int printf(const char *restrict fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vfprintf(stdout, fmt, ap);
  va_end(ap);
  return r;
}

int fprintf(FILE *restrict f, const char *restrict fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vfprintf(f, fmt, ap);
  va_end(ap);
  return r;
}

int snprintf(char *restrict buf, size_t size, const char *restrict fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vsnprintf(buf, size, fmt, ap);
  va_end(ap);
  return r;
}
