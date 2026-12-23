#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <sys/select.h>
#include <sys/time.h>

/* Milliseconds for poll, rounded up. */
static int to_ms(const struct timeval *t) {
  if (!t)
    return -1;
  if (t->tv_sec >= INT_MAX / 1000 - 1)
    return INT_MAX;
  return (int)(t->tv_sec * 1000 + (t->tv_usec + 999) / 1000);
}

int select(int nfds, fd_set *restrict readfds, fd_set *restrict writefds,
           fd_set *restrict exceptfds, struct timeval *restrict timeout) {
  if (nfds < 0 || nfds > FD_SETSIZE ||
      (timeout && (timeout->tv_sec < 0 || timeout->tv_usec < 0))) {
    errno = EINVAL;
    return -1;
  }

  struct pollfd fds[FD_SETSIZE];
  nfds_t count = 0;
  for (int fd = 0; fd < nfds; fd++) {
    short events = 0;
    if (readfds && FD_ISSET(fd, readfds))
      events |= POLLIN;
    if (writefds && FD_ISSET(fd, writefds))
      events |= POLLOUT;
    if (events || (exceptfds && FD_ISSET(fd, exceptfds)))
      fds[count++] = (struct pollfd){.fd = fd, .events = events};
  }

  if (poll(fds, count, to_ms(timeout)) < 0)
    return -1;
  for (nfds_t i = 0; i < count; i++)
    if (fds[i].revents & POLLNVAL) {
      errno = EBADF;
      return -1;
    }

  /* There is nothing exceptional to report. */
  if (exceptfds)
    FD_ZERO(exceptfds);
  int ready = 0;
  for (nfds_t i = 0; i < count; i++) {
    int fd = fds[i].fd;
    if (fds[i].events & POLLIN) {
      if (fds[i].revents & (POLLIN | POLLHUP | POLLERR))
        ready++;
      else
        FD_CLR(fd, readfds);
    }
    if (fds[i].events & POLLOUT) {
      if (fds[i].revents & (POLLOUT | POLLERR))
        ready++;
      else
        FD_CLR(fd, writefds);
    }
  }
  return ready;
}
