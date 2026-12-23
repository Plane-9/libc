#include "internal/syscall.h"
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int execve(const char *path, char *const argv[], char *const envp[]) {
  const char *const *args = (const char *const *)argv;
  const char *const *env = (const char *const *)envp;
  size_t len = __argv_pack(args, NULL, 0);
  size_t env_len = __argv_pack(env, NULL, 0);
  char *packed = malloc(len + env_len);
  if (!packed && len + env_len)
    return -1;
  __argv_pack(args, packed, len);
  __argv_pack(env, packed + len, env_len);

  /* returns only on failure */
  __exec(path, packed, len, packed + len, env_len);
  int saved = errno;
  free(packed);
  errno = saved;
  return -1;
}

int execv(const char *path, char *const argv[]) {
  return execve(path, argv, environ);
}

int execvp(const char *file, char *const argv[]) {
  if (!*file) {
    errno = ENOENT;
    return -1;
  }
  if (strchr(file, '/'))
    return execv(file, argv);

  const char *path = getenv("PATH");
  if (!path)
    path = "/bin";

  size_t flen = strlen(file);
  for (;;) {
    const char *end = strchr(path, ':');
    size_t dlen = end ? (size_t)(end - path) : strlen(path);

    char full[__PATH_MAX];
    if (dlen + flen + 2 <= sizeof full) {
      size_t n = 0;
      if (dlen) { /* an empty entry is the working directory */
        memcpy(full, path, dlen);
        full[dlen] = '/';
        n = dlen + 1;
      }
      memcpy(full + n, file, flen + 1);
      execv(full, argv);
      if (errno != ENOENT && errno != ENOTDIR)
        return -1;
    }
    if (!end)
      break;
    path = end + 1;
  }
  errno = ENOENT;
  return -1;
}

/* Collects the variadic arguments of execl* into `argv`. */
#define COLLECT(argv, ap, arg)                                                 \
  va_list count;                                                               \
  va_start(ap, arg);                                                           \
  va_copy(count, ap);                                                          \
  size_t argc = 0;                                                             \
  for (const char *a = arg; a; a = va_arg(count, const char *))                \
    argc++;                                                                    \
  va_end(count);                                                               \
  char *argv[argc + 1];                                                        \
  argv[0] = (char *)arg;                                                       \
  for (size_t i = 1; i <= argc; i++)                                           \
  argv[i] = va_arg(ap, char *)

int execl(const char *path, const char *arg, ...) {
  va_list ap;
  COLLECT(argv, ap, arg);
  va_end(ap);
  return execv(path, argv);
}

int execlp(const char *file, const char *arg, ...) {
  va_list ap;
  COLLECT(argv, ap, arg);
  va_end(ap);
  return execvp(file, argv);
}

int execle(const char *path, const char *arg, ...) {
  va_list ap;
  COLLECT(argv, ap, arg);
  char *const *envp = va_arg(ap, char *const *);
  va_end(ap);
  return execve(path, argv, envp);
}
