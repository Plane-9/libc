#pragma once

#include <netinet/in.h>
#include <stddef.h>
#include <stdint.h>

#define __NETD "/etc/netd"
#define __SOCK_MAX_FDS 1024
#define __SOCK_TEXT_MAX 256

#define __SOCK_NONBLOCK 1
#define __SOCK_RD_SHUT 2
#define __SOCK_WR_SHUT 4
/* UDP: announced, so datagrams start with the peer address. */
#define __SOCK_ANNOUNCED 8
#define __SOCK_CONNECTED 16
#define __SOCK_REUSEADDR 32
#define __SOCK_BROADCAST 64
#define __SOCK_NODELAY 128

/* State that netd does not keep. The descriptor is the `data` file of a
 * conversation. */
struct __sock {
  int type; /* SOCK_*, or 0 if the descriptor is not known to be a socket */
  uint32_t id;
  uint32_t flags;            /* __SOCK_* */
  uint32_t recv_ms, send_ms; /* timeouts, 0 for none */
  struct sockaddr_in peer;
};

/* Returns the cached socket of `fd`, or NULL. */
struct __sock *__sock_known(int fd);
/* Like __sock_known, but also finds inherited sockets. Sets errno on
 * failure. */
struct __sock *__sock_get(int fd);
void __sock_set(int fd, const struct __sock *s);
void __sock_forget(int fd);
void __sock_dup(int from, int to);
/* Copies `s` to the duplicates of its descriptor. */
void __sock_share(const struct __sock *s);

/* Writes a command to the `ctrl` file. */
int __sock_command(const struct __sock *s, const char *command);
/* Reads the `ctrl` file, NUL-terminated. */
int __sock_status(const struct __sock *s, char text[__SOCK_TEXT_MAX]);
/* Copies the value of `key` in a status; empty if there is none. */
void __sock_field(const char *text, const char *key, char *out, size_t cap);
/* Parses `address:port`, where `*` is any address. Returns 0 if it is not one.
 */
int __sock_parse(const char *text, struct sockaddr_in *addr);
void __sock_path(const struct __sock *s, const char *file, char out[64]);

/* Takes a free port if a UDP socket has none yet. */
int __sock_announce(struct __sock *s);
/* Waits for `events`, or fails with EAGAIN if the socket or `flags` is
 * non-blocking. */
int __sock_wait(int fd, const struct __sock *s, short events, int flags);

/* Receives a message, or part of a stream. `from` may be NULL; `out_flags` gets
 * MSG_TRUNC. */
ssize_t __sock_recv(int fd, struct __sock *s, void *buf, size_t len, int flags,
                    struct sockaddr_in *from, int *out_flags);
ssize_t __sock_send(int fd, struct __sock *s, const void *buf, size_t len,
                    int flags, const struct sockaddr_in *to);
