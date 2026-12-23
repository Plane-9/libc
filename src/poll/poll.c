#include <errno.h>
#include <poll.h>

#include "internal/syscall.h"

int poll(struct pollfd *fds, nfds_t nfds, int timeout) {
  return (int)__poll(fds, nfds, timeout < 0 ? UINT64_MAX : (uint64_t)timeout);
}
