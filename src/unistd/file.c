#include <fcntl.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>

#include "internal/socket.h"
#include "internal/syscall.h"
#include "unistd/internal.h"

int open(const char *path, int flags, ...) {
  if (!(flags & O_CREAT))
    return (int)__open(path, (uint32_t)flags);
  va_list ap;
  va_start(ap, flags);
  mode_t mode = va_arg(ap, mode_t);
  va_end(ap);
  return (int)__open_mode(path, (uint32_t)flags, __masked(mode));
}

/* Offset -1 means the current file position. */
ssize_t read(int fd, void *buf, size_t len) {
  struct __sock *s = __sock_known(fd);
  if (s) {
    int flags = 0;
    return __sock_recv(fd, s, buf, len, 0, NULL, &flags);
  }
  return (ssize_t)__read((uint32_t)fd, buf, len, (uint64_t)-1);
}

/* Offset -1 means the current file position. */
ssize_t write(int fd, const void *buf, size_t len) {
  struct __sock *s = __sock_known(fd);
  if (s)
    return __sock_send(fd, s, buf, len, 0, NULL);
  return (ssize_t)__write((uint32_t)fd, buf, len, (uint64_t)-1);
}

off_t lseek(int fd, off_t offset, int whence) {
  return (off_t)__seek((uint32_t)fd, offset, whence);
}

int close(int fd) {
  /* Before closing, as another thread may reuse the number right after. */
  __sock_forget(fd);
  return (int)__close((uint32_t)fd);
}
