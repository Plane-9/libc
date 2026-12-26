#include "internal/socket.h"
#include <errno.h>
#include <sys/uio.h>
#include <unistd.h>

static int check(const struct iovec *iov, int count) {
  size_t total = 0;
  for (int i = 0; i < count; i++)
    if (__builtin_add_overflow(total, iov[i].iov_len, &total))
      count = -1;
  if (count < 0 || count > IOV_MAX || (ssize_t)total < 0) {
    errno = EINVAL;
    return -1;
  }
  return 0;
}

ssize_t readv(int fd, const struct iovec *iov, int count) {
  if (check(iov, count) < 0)
    return -1;
  if (__sock_known(fd)) {
    struct msghdr msg = {.msg_iov = (struct iovec *)iov,
                         .msg_iovlen = (size_t)count};
    return recvmsg(fd, &msg, 0);
  }
  ssize_t done = 0;
  for (int i = 0; i < count; i++) {
    if (!iov[i].iov_len)
      continue;
    ssize_t n = read(fd, iov[i].iov_base, iov[i].iov_len);
    if (n < 0)
      return done ? done : -1;
    done += n;
    if ((size_t)n < iov[i].iov_len)
      break;
  }
  return done;
}

ssize_t writev(int fd, const struct iovec *iov, int count) {
  if (check(iov, count) < 0)
    return -1;
  if (__sock_known(fd)) {
    struct msghdr msg = {.msg_iov = (struct iovec *)iov,
                         .msg_iovlen = (size_t)count};
    return sendmsg(fd, &msg, 0);
  }
  ssize_t done = 0;
  for (int i = 0; i < count; i++) {
    if (!iov[i].iov_len)
      continue;
    ssize_t n = write(fd, iov[i].iov_base, iov[i].iov_len);
    if (n < 0)
      return done ? done : -1;
    done += n;
    if ((size_t)n < iov[i].iov_len)
      break;
  }
  return done;
}
