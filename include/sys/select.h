#pragma once

#include <sys/types.h>
#include <time.h>

#define FD_SETSIZE 1024

typedef struct {
  unsigned long fds_bits[FD_SETSIZE / (8 * sizeof(unsigned long))];
} fd_set;

#define FD_ZERO(s)                                                             \
  do {                                                                         \
    for (unsigned _i = 0; _i < sizeof((s)->fds_bits) / sizeof(unsigned long);  \
         _i++)                                                                 \
      (s)->fds_bits[_i] = 0;                                                   \
  } while (0)
#define FD_SET(fd, s)                                                          \
  ((s)->fds_bits[(fd) / (8 * sizeof(unsigned long))] |=                        \
   1UL << ((fd) % (8 * sizeof(unsigned long))))
#define FD_CLR(fd, s)                                                          \
  ((s)->fds_bits[(fd) / (8 * sizeof(unsigned long))] &=                        \
   ~(1UL << ((fd) % (8 * sizeof(unsigned long)))))
#define FD_ISSET(fd, s)                                                        \
  (((s)->fds_bits[(fd) / (8 * sizeof(unsigned long))] >>                       \
    ((fd) % (8 * sizeof(unsigned long)))) &                                    \
   1UL)

struct timeval;

int select(int nfds, fd_set *restrict readfds, fd_set *restrict writefds,
           fd_set *restrict exceptfds, struct timeval *restrict timeout);
