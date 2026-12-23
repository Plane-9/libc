#include "internal/lock.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static char **owned;
/* Recursive: putenv can call unsetenv. */
static __rlock_t lock;

void __env_fork_lock(void) { __rlock(&lock); }
void __env_fork_unlock(void) { __runlock(&lock); }

static int bad_name(const char *name) {
  return !name || !*name || strchr(name, '=');
}

static char **find(const char *name, size_t len) {
  if (environ)
    for (char **e = environ; *e; e++)
      if (strncmp(*e, name, len) == 0 && (*e)[len] == '=')
        return e;
  return NULL;
}

static int append(char *entry) {
  size_t n = 0;
  while (environ && environ[n])
    n++;
  int mine = owned && environ == owned;
  char **next = realloc(mine ? owned : NULL, (n + 2) * sizeof *next);
  if (!next) {
    errno = ENOMEM;
    return -1;
  }
  if (!mine) {
    if (n)
      memcpy(next, environ, n * sizeof *next);
    free(owned);
  }
  next[n] = entry;
  next[n + 1] = NULL;
  environ = owned = next;
  return 0;
}

static int set_locked(const char *name, const char *value, int overwrite) {
  if (bad_name(name)) {
    errno = EINVAL;
    return -1;
  }
  size_t len = strlen(name);
  char **slot = find(name, len);
  if (slot && !overwrite)
    return 0;

  size_t vlen = strlen(value);
  char *entry = malloc(len + vlen + 2);
  if (!entry) {
    errno = ENOMEM;
    return -1;
  }
  memcpy(entry, name, len);
  entry[len] = '=';
  memcpy(entry + len + 1, value, vlen + 1);

  /* The old string is not freed: getenv callers may still hold it. */
  if (slot) {
    *slot = entry;
    return 0;
  }
  if (append(entry) < 0) {
    free(entry);
    return -1;
  }
  return 0;
}

static int unset_locked(const char *name) {
  if (bad_name(name)) {
    errno = EINVAL;
    return -1;
  }
  size_t len = strlen(name);
  char **e;
  while ((e = find(name, len)))
    do
      e[0] = e[1];
    while (*e++);
  return 0;
}

static int put_locked(char *string) {
  char *eq = strchr(string, '=');
  if (!eq)
    return unset_locked(string);
  char **slot = find(string, (size_t)(eq - string));
  if (slot) {
    *slot = string;
    return 0;
  }
  return append(string);
}

int setenv(const char *name, const char *value, int overwrite) {
  __rlock(&lock);
  int r = set_locked(name, value, overwrite);
  __runlock(&lock);
  return r;
}

int unsetenv(const char *name) {
  __rlock(&lock);
  int r = unset_locked(name);
  __runlock(&lock);
  return r;
}

/* The string itself becomes part of the environment. */
int putenv(char *string) {
  __rlock(&lock);
  int r = put_locked(string);
  __runlock(&lock);
  return r;
}
