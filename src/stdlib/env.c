#include <errno.h>
#include <stdlib.h>
#include <string.h>

static char **owned;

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

int setenv(const char *name, const char *value, int overwrite) {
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

int unsetenv(const char *name) {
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

/* The string itself becomes part of the environment. */
int putenv(char *string) {
  char *eq = strchr(string, '=');
  if (!eq)
    return unsetenv(string);
  char **slot = find(string, (size_t)(eq - string));
  if (slot) {
    *slot = string;
    return 0;
  }
  return append(string);
}
