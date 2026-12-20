#include <stdint.h>
#include <stdlib.h>
#include <wchar.h>
#include <wctype.h>

size_t wcslen(const wchar_t *s) {
  const wchar_t *p = s;
  while (*p)
    p++;
  return (size_t)(p - s);
}

size_t wcsnlen(const wchar_t *s, size_t n) {
  size_t i = 0;
  while (i < n && s[i])
    i++;
  return i;
}

wchar_t *wcpcpy(wchar_t *restrict dest, const wchar_t *restrict src) {
  while ((*dest = *src++))
    dest++;
  return dest;
}

wchar_t *wcscpy(wchar_t *restrict dest, const wchar_t *restrict src) {
  wcpcpy(dest, src);
  return dest;
}

wchar_t *wcsncpy(wchar_t *restrict dest, const wchar_t *restrict src,
                 size_t n) {
  size_t i = 0;
  for (; i < n && src[i]; i++)
    dest[i] = src[i];
  for (; i < n; i++)
    dest[i] = 0;
  return dest;
}

wchar_t *wcscat(wchar_t *restrict dest, const wchar_t *restrict src) {
  wcpcpy(dest + wcslen(dest), src);
  return dest;
}

wchar_t *wcsncat(wchar_t *restrict dest, const wchar_t *restrict src,
                 size_t n) {
  wchar_t *p = dest + wcslen(dest);
  while (n-- && *src)
    *p++ = *src++;
  *p = 0;
  return dest;
}

int wcsncmp(const wchar_t *a, const wchar_t *b, size_t n) {
  for (; n; n--, a++, b++) {
    if (*a != *b)
      return *a < *b ? -1 : 1;
    if (!*a)
      break;
  }
  return 0;
}

int wcscmp(const wchar_t *a, const wchar_t *b) {
  return wcsncmp(a, b, (size_t)-1);
}

int wcscoll(const wchar_t *a, const wchar_t *b) { return wcscmp(a, b); }

size_t wcsxfrm(wchar_t *restrict dest, const wchar_t *restrict src, size_t n) {
  size_t len = wcslen(src);
  if (len < n)
    wcscpy(dest, src);
  return len;
}

int wcsncasecmp(const wchar_t *a, const wchar_t *b, size_t n) {
  for (; n; n--, a++, b++) {
    wint_t x = towlower((wint_t)*a), y = towlower((wint_t)*b);
    if (x != y)
      return x < y ? -1 : 1;
    if (!x)
      break;
  }
  return 0;
}

int wcscasecmp(const wchar_t *a, const wchar_t *b) {
  return wcsncasecmp(a, b, (size_t)-1);
}

wchar_t *wcschr(const wchar_t *s, wchar_t c) {
  for (;; s++) {
    if (*s == c)
      return (wchar_t *)s;
    if (!*s)
      return NULL;
  }
}

wchar_t *wcsrchr(const wchar_t *s, wchar_t c) {
  const wchar_t *found = NULL;
  for (;; s++) {
    if (*s == c)
      found = s;
    if (!*s)
      return (wchar_t *)found;
  }
}

wchar_t *wcsstr(const wchar_t *haystack, const wchar_t *needle) {
  size_t n = wcslen(needle);
  if (!n)
    return (wchar_t *)haystack;
  for (; *haystack; haystack++)
    if (wcsncmp(haystack, needle, n) == 0)
      return (wchar_t *)haystack;
  return NULL;
}

size_t wcsspn(const wchar_t *s, const wchar_t *accept) {
  size_t i = 0;
  while (s[i] && wcschr(accept, s[i]))
    i++;
  return i;
}

size_t wcscspn(const wchar_t *s, const wchar_t *reject) {
  size_t i = 0;
  while (s[i] && !wcschr(reject, s[i]))
    i++;
  return i;
}

wchar_t *wcspbrk(const wchar_t *s, const wchar_t *accept) {
  s += wcscspn(s, accept);
  return *s ? (wchar_t *)s : NULL;
}

wchar_t *wcstok(wchar_t *restrict s, const wchar_t *restrict delim,
                wchar_t **restrict save) {
  if (!s && !(s = *save))
    return NULL;
  s += wcsspn(s, delim);
  if (!*s) {
    *save = NULL;
    return NULL;
  }
  wchar_t *end = s + wcscspn(s, delim);
  if (*end)
    *end++ = 0;
  else
    end = NULL;
  *save = end;
  return s;
}

wchar_t *wcsdup(const wchar_t *s) {
  size_t n = wcslen(s) + 1;
  wchar_t *copy = malloc(n * sizeof *s);
  return copy ? wmemcpy(copy, s, n) : NULL;
}

wchar_t *wmemchr(const wchar_t *s, wchar_t c, size_t n) {
  for (; n; n--, s++)
    if (*s == c)
      return (wchar_t *)s;
  return NULL;
}

int wmemcmp(const wchar_t *a, const wchar_t *b, size_t n) {
  for (; n; n--, a++, b++)
    if (*a != *b)
      return *a < *b ? -1 : 1;
  return 0;
}

wchar_t *wmemcpy(wchar_t *restrict dest, const wchar_t *restrict src,
                 size_t n) {
  for (size_t i = 0; i < n; i++)
    dest[i] = src[i];
  return dest;
}

wchar_t *wmemmove(wchar_t *dest, const wchar_t *src, size_t n) {
  if ((uintptr_t)dest <= (uintptr_t)src)
    for (size_t i = 0; i < n; i++)
      dest[i] = src[i];
  else
    while (n--)
      dest[n] = src[n];
  return dest;
}

wchar_t *wmemset(wchar_t *s, wchar_t c, size_t n) {
  for (size_t i = 0; i < n; i++)
    s[i] = c;
  return s;
}

int wcwidth(wchar_t c) {
  if (!c)
    return 0;
  return iswprint((wint_t)c) ? 1 : -1;
}

int wcswidth(const wchar_t *s, size_t n) {
  int width = 0;
  for (; n && *s; n--, s++) {
    int w = wcwidth(*s);
    if (w < 0)
      return -1;
    width += w;
  }
  return width;
}
