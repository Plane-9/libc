#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../internal/path.h"

#define MAX_LINKS 40

char *realpath(const char *restrict path, char *restrict resolved) {
  char rest[__PATH_MAX], out[__PATH_MAX], target[__PATH_MAX];
  int links = 0;

  if (!path || !*path) {
    errno = path ? ENOENT : EINVAL;
    return NULL;
  }
  size_t len = strlen(path);
  if (len >= sizeof rest) {
    errno = ENAMETOOLONG;
    return NULL;
  }
  memcpy(rest, path, len + 1);

  /* "" stands for the root, so that appending "/name" always works. */
  size_t used = 0;
  if (path[0] != '/') {
    long n = __getcwd(out);
    if (n < 0)
      return NULL;
    used = n == 1 ? 0 : (size_t)n;
  }

  char *next = rest;
  while (*next) {
    size_t n = strcspn(next, "/");
    char *name = next;
    next += n + (next[n] == '/');

    if (n == 0 || (n == 1 && name[0] == '.'))
      continue;
    if (n == 2 && name[0] == '.' && name[1] == '.') {
      while (used > 0 && out[--used] != '/')
        ;
      continue;
    }
    if (used + n + 2 > sizeof out) {
      errno = ENAMETOOLONG;
      return NULL;
    }
    size_t parent = used;
    out[used++] = '/';
    memcpy(out + used, name, n);
    used += n;
    out[used] = '\0';

    int saved = errno;
    ssize_t t = readlink(out, target, sizeof target - 1);
    errno = saved;
    if (t < 0) {
      struct stat st;
      if (stat(out, &st) < 0)
        return NULL;
      if (*next && !S_ISDIR(st.st_mode)) {
        errno = ENOTDIR;
        return NULL;
      }
      continue;
    }

    if (++links > MAX_LINKS) {
      errno = ELOOP;
      return NULL;
    }
    size_t tail = strlen(next);
    if ((size_t)t + tail + 2 > sizeof rest) {
      errno = ENAMETOOLONG;
      return NULL;
    }
    memmove(rest + t + 1, next, tail + 1);
    memcpy(rest, target, t);
    rest[t] = '/';
    next = rest;
    used = target[0] == '/' ? 0 : parent;
  }

  if (used == 0)
    out[used++] = '/';
  out[used] = '\0';
  if (resolved)
    return memcpy(resolved, out, used + 1);
  return strdup(out);
}
