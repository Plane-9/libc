#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "internal/syscall.h"

int open(const char *path, int flags, ...) {
  if ((flags & O_CREAT) && (flags & O_EXCL)) {
    if (__create_file(path, 0, 0) < 0)
      return -1;
    flags &= ~(O_CREAT | O_EXCL);
  }
  return (int)__open(path, (uint32_t)flags);
}

/* Offset -1 means the current file position. */
ssize_t read(int fd, void *buf, size_t len) {
  return (ssize_t)__read((uint32_t)fd, buf, len, (uint64_t)-1);
}

/* Offset -1 means the current file position. */
ssize_t write(int fd, const void *buf, size_t len) {
  return (ssize_t)__write((uint32_t)fd, buf, len, (uint64_t)-1);
}

off_t lseek(int fd, off_t offset, int whence) {
  return (off_t)__seek((uint32_t)fd, offset, whence);
}

int close(int fd) { return (int)__close((uint32_t)fd); }
