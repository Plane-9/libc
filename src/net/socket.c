#include "internal/socket.h"
#include "internal/syscall.h"
#include <errno.h>
#include <limits.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

/* The buffers of netd, which have a fixed size. */
#define TCP_BUFFER (32 * 1024)
#define UDP_BUFFER (64 * 1024)

static int fail(int error) {
  errno = error;
  return -1;
}

static int close_keeping_errno(int64_t fd) {
  int saved = errno;
  __close((uint32_t)fd);
  errno = saved;
  return -1;
}

static int check_address(const struct sockaddr *addr, socklen_t len,
                         struct sockaddr_in *out) {
  if (!addr || len < sizeof addr->sa_family)
    return fail(EINVAL);
  if (addr->sa_family != AF_INET)
    return fail(EAFNOSUPPORT);
  if (len < sizeof *out)
    return fail(EINVAL);
  memcpy(out, addr, sizeof *out);
  return 0;
}

/* Truncates as POSIX asks, but reports the full length. */
static void give_address(const struct sockaddr_in *from, struct sockaddr *addr,
                         socklen_t *len) {
  if (!addr || !len)
    return;
  memcpy(addr, from, *len < sizeof *from ? *len : sizeof *from);
  *len = sizeof *from;
}

static int address_command(const struct __sock *s, const char *verb,
                           const struct sockaddr_in *addr) {
  uint8_t b[4];
  memcpy(b, &addr->sin_addr, 4);
  char text[48];
  snprintf(text, sizeof text, "%s=%u.%u.%u.%u:%u", verb, b[0], b[1], b[2], b[3],
           ntohs(addr->sin_port));
  return __sock_command(s, text);
}

static void state_of(const struct __sock *s, char *state, size_t cap) {
  char text[__SOCK_TEXT_MAX];
  int saved = errno;
  if (__sock_status(s, text) < 0)
    text[0] = '\0';
  errno = saved;
  __sock_field(text, "state", state, cap);
}

static int is_handshaking(const char *state) {
  return strncmp(state, "syn-", 4) == 0;
}

/* Opens a socket for the conversation of `ctrl`, and closes `ctrl`. */
static int from_ctrl(int64_t ctrl, int type, int flags,
                     struct sockaddr_in *peer) {
  char text[__SOCK_TEXT_MAX], value[32];
  int64_t n = __read((uint32_t)ctrl, text, sizeof text - 1, __CURRENT_OFFSET);
  if (n < 0)
    return close_keeping_errno(ctrl);
  text[n] = '\0';
  struct __sock s = {.type = type};
  __sock_field(text, "id", value, sizeof value);
  s.id = (uint32_t)strtoul(value, NULL, 10);
  if (flags & SOCK_NONBLOCK)
    s.flags |= __SOCK_NONBLOCK;
  if (peer) {
    __sock_field(text, "remote", value, sizeof value);
    if (!__sock_parse(value, peer))
      memset(peer, 0, sizeof *peer);
  }

  char path[64];
  __sock_path(&s, "data", path);
  uint32_t mode = __OPEN_FLAG_READ | __OPEN_FLAG_WRITE;
  if (flags & SOCK_CLOEXEC)
    mode |= __OPEN_FLAG_CLOEXEC;
  int64_t fd = __open(path, mode);
  close_keeping_errno(ctrl);
  if (fd < 0)
    return -1;
  __sock_set((int)fd, &s);
  return (int)fd;
}

int socket(int domain, int type, int protocol) {
  int flags = type & (SOCK_NONBLOCK | SOCK_CLOEXEC);
  type &= ~flags;
  if (domain != AF_INET)
    return fail(EAFNOSUPPORT);
  int expected = type == SOCK_STREAM  ? IPPROTO_TCP
                 : type == SOCK_DGRAM ? IPPROTO_UDP
                                      : -1;
  if (expected < 0 || (protocol && protocol != expected))
    return fail(EPROTONOSUPPORT);

  int64_t ctrl =
      __open(type == SOCK_STREAM ? __NETD "/tcp/clone" : __NETD "/udp/clone",
             __OPEN_FLAG_READ | __OPEN_FLAG_WRITE | __OPEN_FLAG_CLOEXEC);
  if (ctrl < 0) {
    if (errno == ENOENT || errno == EIO) /* netd is not running */
      errno = ENETDOWN;
    else if (errno == ENOSPC)
      errno = ENOBUFS;
    return -1;
  }
  return from_ctrl(ctrl, type, flags, NULL);
}

int bind(int fd, const struct sockaddr *addr, socklen_t len) {
  struct __sock *s = __sock_get(fd);
  struct sockaddr_in local;
  if (!s || check_address(addr, len, &local) < 0)
    return -1;
  /* A bound UDP socket receives at once, so announce it now. */
  int stream = s->type == SOCK_STREAM;
  if (address_command(s, stream ? "bind" : "announce", &local) < 0) {
    if (errno == EEXIST)
      return fail(EADDRINUSE);
    if (errno == ENOSPC)
      return fail(EADDRNOTAVAIL);
    if (errno == EINVAL) {
      char state[32];
      state_of(s, state, sizeof state);
      if (strcmp(state, "idle") == 0)
        errno = EADDRNOTAVAIL;
    }
    return -1;
  }
  if (!stream) {
    s->flags |= __SOCK_ANNOUNCED;
    __sock_share(s);
  }
  return 0;
}

/* Returns why the last connect failed, or 0. */
static int connect_error(const struct __sock *s) {
  char text[__SOCK_TEXT_MAX], error[32];
  if (__sock_status(s, text) < 0)
    return ENOTCONN;
  __sock_field(text, "error", error, sizeof error);
  if (strcmp(error, "refused") == 0)
    return ECONNREFUSED;
  if (strcmp(error, "timeout") == 0)
    return ETIMEDOUT;
  if (strcmp(error, "unreachable") == 0)
    return ENETUNREACH;
  return error[0] ? EIO : 0;
}

int connect(int fd, const struct sockaddr *addr, socklen_t len) {
  struct __sock *s = __sock_get(fd);
  struct sockaddr_in peer;
  if (!s || check_address(addr, len, &peer) < 0)
    return -1;
  if (peer.sin_addr.s_addr == htonl(INADDR_ANY))
    peer.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

  int dial = s->type == SOCK_STREAM && s->flags & __SOCK_NONBLOCK;
  if (address_command(s, dial ? "dial" : "connect", &peer) == 0) {
    if (dial)
      return fail(EINPROGRESS);
    if (s->type == SOCK_DGRAM) {
      s->flags = (s->flags & ~__SOCK_ANNOUNCED) | __SOCK_CONNECTED;
      s->peer = peer;
      __sock_share(s);
    }
    return 0;
  }
  if (errno == EIO) {
    int error = connect_error(s);
    return fail(error ? error : EIO);
  }
  if (errno == EINVAL) {
    char state[32];
    state_of(s, state, sizeof state);
    if (is_handshaking(state))
      errno = EALREADY;
    else if (strcmp(state, "announced") == 0 && s->type == SOCK_STREAM)
      errno = EOPNOTSUPP;
    else if (peer.sin_port && strcmp(state, "idle") != 0 &&
             strcmp(state, "bound") != 0 && strcmp(state, "announced") != 0)
      errno = EISCONN;
  }
  return -1;
}

int listen(int fd, int backlog) {
  (void)backlog; /* netd queues up to SOMAXCONN per interface */
  struct __sock *s = __sock_get(fd);
  if (!s)
    return -1;
  if (s->type != SOCK_STREAM)
    return fail(EOPNOTSUPP);

  char text[__SOCK_TEXT_MAX], state[32], local[32];
  if (__sock_status(s, text) < 0)
    return -1;
  __sock_field(text, "state", state, sizeof state);
  if (strcmp(state, "announced") == 0)
    return 0;
  char command[48] = "announce=0";
  if (strcmp(state, "bound") == 0) {
    __sock_field(text, "local", local, sizeof local);
    snprintf(command, sizeof command, "announce=%s", local);
  } else if (strcmp(state, "idle") != 0) {
    return fail(EINVAL);
  }
  if (__sock_command(s, command) < 0)
    return errno == EEXIST ? fail(EADDRINUSE) : -1;
  return 0;
}

int accept4(int fd, struct sockaddr *restrict addr, socklen_t *restrict len,
            int flags) {
  struct __sock *s = __sock_get(fd);
  if (!s)
    return -1;
  if (flags & ~(SOCK_NONBLOCK | SOCK_CLOEXEC))
    return fail(EINVAL);
  if (s->type != SOCK_STREAM)
    return fail(EOPNOTSUPP);
  if (__sock_wait(fd, s, POLLIN, 0) < 0)
    return -1;

  char path[64];
  __sock_path(s, "listen", path);
  int64_t ctrl = __open(path, __OPEN_FLAG_READ | __OPEN_FLAG_CLOEXEC);
  if (ctrl < 0) {
    if (errno == ENOSPC)
      errno = ENOBUFS;
    return -1;
  }
  struct sockaddr_in peer;
  int new = from_ctrl(ctrl, SOCK_STREAM, flags, &peer);
  if (new >= 0)
    give_address(&peer, addr, len);
  return new;
}

int accept(int fd, struct sockaddr *restrict addr, socklen_t *restrict len) {
  return accept4(fd, addr, len, 0);
}

int shutdown(int fd, int how) {
  struct __sock *s = __sock_get(fd);
  if (!s)
    return -1;
  if (how < SHUT_RD || how > SHUT_RDWR)
    return fail(EINVAL);

  char text[__SOCK_TEXT_MAX], remote[32];
  if (__sock_status(s, text) < 0)
    return -1;
  __sock_field(text, "remote", remote, sizeof remote);
  if (!remote[0])
    return fail(ENOTCONN);
  if (how != SHUT_RD) {
    if (s->type == SOCK_STREAM && __sock_command(s, "shutdown") < 0)
      return errno == EINVAL ? fail(ENOTCONN) : -1;
    s->flags |= __SOCK_WR_SHUT;
  }
  if (how != SHUT_WR)
    s->flags |= __SOCK_RD_SHUT;
  __sock_share(s);
  return 0;
}

int getsockname(int fd, struct sockaddr *restrict addr,
                socklen_t *restrict len) {
  struct __sock *s = __sock_get(fd);
  char text[__SOCK_TEXT_MAX], value[32];
  if (!s || __sock_status(s, text) < 0)
    return -1;
  struct sockaddr_in local;
  __sock_field(text, "local", value, sizeof value);
  if (!__sock_parse(value, &local))
    local = (struct sockaddr_in){.sin_family = AF_INET};
  give_address(&local, addr, len);
  return 0;
}

int getpeername(int fd, struct sockaddr *restrict addr,
                socklen_t *restrict len) {
  struct __sock *s = __sock_get(fd);
  char text[__SOCK_TEXT_MAX], state[32], value[32];
  if (!s || __sock_status(s, text) < 0)
    return -1;
  struct sockaddr_in peer;
  __sock_field(text, "state", state, sizeof state);
  __sock_field(text, "remote", value, sizeof value);
  if (is_handshaking(state) || !__sock_parse(value, &peer))
    return fail(ENOTCONN);
  give_address(&peer, addr, len);
  return 0;
}

static uint32_t option_flag(int level, int option) {
  if (level == IPPROTO_TCP)
    return option == TCP_NODELAY ? __SOCK_NODELAY : 0;
  if (level != SOL_SOCKET)
    return 0;
  return option == SO_REUSEADDR   ? __SOCK_REUSEADDR
         : option == SO_BROADCAST ? __SOCK_BROADCAST
                                  : 0;
}

static int set_timeout(struct __sock *s, int option, const void *value,
                       socklen_t len) {
  struct timeval t;
  if (len < sizeof t)
    return fail(EINVAL);
  memcpy(&t, value, sizeof t);
  if (t.tv_sec < 0 || t.tv_usec < 0 || t.tv_usec >= 1000000)
    return fail(EDOM);
  uint32_t *ms = option == SO_RCVTIMEO ? &s->recv_ms : &s->send_ms;
  if (t.tv_sec >= INT_MAX / 1000)
    *ms = INT_MAX;
  else
    *ms = (uint32_t)(t.tv_sec * 1000 + (t.tv_usec + 999) / 1000);
  __sock_share(s);
  return 0;
}

int setsockopt(int fd, int level, int option, const void *value,
               socklen_t len) {
  struct __sock *s = __sock_get(fd);
  if (!s)
    return -1;
  if (level == SOL_SOCKET && (option == SO_RCVTIMEO || option == SO_SNDTIMEO))
    return set_timeout(s, option, value, len);

  int on;
  if (len < sizeof on)
    return fail(EINVAL);
  memcpy(&on, value, sizeof on);
  uint32_t flag = option_flag(level, option);
  if (flag) {
    if (flag == __SOCK_NODELAY) {
      if (s->type != SOCK_STREAM)
        return fail(ENOPROTOOPT);
      if (__sock_command(s, on ? "nodelay=on" : "nodelay=off") < 0)
        return -1;
    }
    s->flags = on ? s->flags | flag : s->flags & ~flag;
    __sock_share(s);
    return 0;
  }
  if (level == SOL_SOCKET) {
    /* Sizes are only hints. */
    if (option == SO_SNDBUF || option == SO_RCVBUF)
      return 0;
    /* Unsupported options may only be turned off. */
    if ((option == SO_KEEPALIVE || option == SO_LINGER) && !on)
      return 0;
  }
  return fail(ENOPROTOOPT);
}

static int give_option(const void *from, size_t size, void *value,
                       socklen_t *len) {
  if (*len > size)
    *len = (socklen_t)size;
  memcpy(value, from, *len);
  return 0;
}

int getsockopt(int fd, int level, int option, void *restrict value,
               socklen_t *restrict len) {
  struct __sock *s = __sock_get(fd);
  if (!s)
    return -1;
  int result = 0;
  uint32_t flag = option_flag(level, option);
  if (flag) {
    result = (s->flags & flag) != 0;
    return give_option(&result, sizeof result, value, len);
  }
  if (level != SOL_SOCKET)
    return fail(ENOPROTOOPT);

  switch (option) {
  case SO_TYPE:
    result = s->type;
    break;
  case SO_ERROR:
    result = connect_error(s);
    break;
  case SO_SNDBUF:
  case SO_RCVBUF:
    result = s->type == SOCK_STREAM ? TCP_BUFFER : UDP_BUFFER;
    break;
  case SO_KEEPALIVE:
    break;
  case SO_LINGER: {
    struct linger off = {0, 0};
    return give_option(&off, sizeof off, value, len);
  }
  case SO_ACCEPTCONN: {
    char state[32];
    state_of(s, state, sizeof state);
    result = s->type == SOCK_STREAM && strcmp(state, "announced") == 0;
    break;
  }
  case SO_RCVTIMEO:
  case SO_SNDTIMEO: {
    uint32_t ms = option == SO_RCVTIMEO ? s->recv_ms : s->send_ms;
    struct timeval t = {ms / 1000, ms % 1000 * 1000};
    return give_option(&t, sizeof t, value, len);
  }
  default:
    return fail(ENOPROTOOPT);
  }
  return give_option(&result, sizeof result, value, len);
}

ssize_t recvfrom(int fd, void *restrict buf, size_t len, int flags,
                 struct sockaddr *restrict addr, socklen_t *restrict addr_len) {
  struct __sock *s = __sock_get(fd);
  if (!s)
    return -1;
  struct sockaddr_in from = {0};
  int out_flags = 0;
  ssize_t n = __sock_recv(fd, s, buf, len, flags, &from, &out_flags);
  /* A stream does not say who sent it. */
  if (n >= 0 && from.sin_family)
    give_address(&from, addr, addr_len);
  else if (n >= 0 && addr && addr_len)
    *addr_len = 0;
  return n;
}

ssize_t recv(int fd, void *buf, size_t len, int flags) {
  return recvfrom(fd, buf, len, flags, NULL, NULL);
}

ssize_t sendto(int fd, const void *buf, size_t len, int flags,
               const struct sockaddr *addr, socklen_t addr_len) {
  struct __sock *s = __sock_get(fd);
  struct sockaddr_in to;
  if (!s)
    return -1;
  if (s->type == SOCK_STREAM)
    addr = NULL;
  if (addr && check_address(addr, addr_len, &to) < 0)
    return -1;
  return __sock_send(fd, s, buf, len, flags, addr ? &to : NULL);
}

ssize_t send(int fd, const void *buf, size_t len, int flags) {
  return sendto(fd, buf, len, flags, NULL, 0);
}

/* Returns the total length of `iov`, or -1. */
static ssize_t total_length(const struct iovec *iov, size_t count) {
  size_t total = 0;
  if (count > IOV_MAX)
    return fail(EMSGSIZE);
  for (size_t i = 0; i < count; i++) {
    if (iov[i].iov_len > (size_t)LONG_MAX - total)
      return fail(EINVAL);
    total += iov[i].iov_len;
  }
  return (ssize_t)total;
}

static void free_keeping_errno(void *p) {
  int saved = errno;
  free(p);
  errno = saved;
}

/* The most one call to netd can fill. */
#define MAX_MESSAGE (64 * 1024)

ssize_t recvmsg(int fd, struct msghdr *msg, int flags) {
  ssize_t total = total_length(msg->msg_iov, msg->msg_iovlen);
  struct __sock *s = __sock_get(fd);
  if (!s || total < 0)
    return -1;
  size_t cap = total;
  if (cap > MAX_MESSAGE && !(flags & MSG_WAITALL))
    cap = MAX_MESSAGE;
  char *buf = malloc(cap ? cap : 1);
  if (!buf)
    return -1;
  struct sockaddr_in from = {0};
  int out_flags = 0;
  ssize_t n = __sock_recv(fd, s, buf, cap, flags, &from, &out_flags);
  size_t done = 0;
  for (size_t i = 0; n > 0 && done < (size_t)n; i++) {
    size_t part = msg->msg_iov[i].iov_len;
    part = part < (size_t)n - done ? part : (size_t)n - done;
    memcpy(msg->msg_iov[i].iov_base, buf + done, part);
    done += part;
  }
  free_keeping_errno(buf);
  if (n < 0)
    return -1;
  if (from.sin_family)
    give_address(&from, msg->msg_name, &msg->msg_namelen);
  else
    msg->msg_namelen = 0;
  msg->msg_controllen = 0;
  msg->msg_flags = out_flags;
  return n;
}

ssize_t sendmsg(int fd, const struct msghdr *msg, int flags) {
  if (msg->msg_controllen)
    return fail(EOPNOTSUPP);
  ssize_t total = total_length(msg->msg_iov, msg->msg_iovlen);
  if (total < 0)
    return -1;
  char *buf = malloc(total ? (size_t)total : 1);
  if (!buf)
    return -1;
  size_t done = 0;
  for (size_t i = 0; i < msg->msg_iovlen; i++) {
    memcpy(buf + done, msg->msg_iov[i].iov_base, msg->msg_iov[i].iov_len);
    done += msg->msg_iov[i].iov_len;
  }
  ssize_t n = sendto(fd, buf, done, flags, msg->msg_name, msg->msg_namelen);
  free_keeping_errno(buf);
  return n;
}
