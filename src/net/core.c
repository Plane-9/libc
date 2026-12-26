#include "internal/path.h"
#include "internal/socket.h"
#include "internal/syscall.h"
#include "unistd/internal.h"
#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>

/* The address, mapped to IPv6, and the big-endian port. */
#define PEER_HEADER 18
#define MAX_DATAGRAM 65507
#define SMALL_DATAGRAM 2048

static struct __sock sockets[__SOCK_MAX_FDS];

struct __sock *__sock_known(int fd) {
  if (fd < 0 || fd >= __SOCK_MAX_FDS || !sockets[fd].type)
    return NULL;
  return &sockets[fd];
}

void __sock_set(int fd, const struct __sock *s) {
  if (fd >= 0 && fd < __SOCK_MAX_FDS)
    sockets[fd] = *s;
}

void __sock_forget(int fd) {
  if (__sock_known(fd))
    sockets[fd].type = 0;
}

void __sock_dup(int from, int to) {
  if (from != to && from >= 0 && from < __SOCK_MAX_FDS)
    __sock_set(to, &sockets[from]);
}

void __sock_share(const struct __sock *s) {
  for (struct __sock *copy = sockets; copy < sockets + __SOCK_MAX_FDS; copy++)
    if (copy != s && copy->type == s->type && copy->id == s->id) {
      copy->flags = s->flags;
      copy->recv_ms = s->recv_ms;
      copy->send_ms = s->send_ms;
      copy->peer = s->peer;
    }
}

void __sock_path(const struct __sock *s, const char *file, char out[64]) {
  const char *dir = s->type == SOCK_STREAM ? __NETD "/tcp/" : __NETD "/udp/";
  size_t n = __join_num(out, dir, s->id, "/");
  strcpy(out + n, file);
}

int __sock_command(const struct __sock *s, const char *command) {
  char path[64];
  __sock_path(s, "ctrl", path);
  int64_t fd = __open(path, __OPEN_FLAG_WRITE | __OPEN_FLAG_CLOEXEC);
  if (fd < 0)
    return -1;
  int64_t r = __write((uint32_t)fd, command, strlen(command), __CURRENT_OFFSET);
  int saved = errno;
  __close((uint32_t)fd);
  errno = saved;
  return r < 0 ? -1 : 0;
}

int __sock_status(const struct __sock *s, char text[__SOCK_TEXT_MAX]) {
  char path[64];
  __sock_path(s, "ctrl", path);
  return __read_text(path, text, __SOCK_TEXT_MAX) < 0 ? -1 : 0;
}

void __sock_field(const char *text, const char *key, char *out, size_t cap) {
  size_t n = strlen(key), len = 0;
  for (const char *line = text; line; line = strchr(line, '\n')) {
    line += *line == '\n';
    if (strncmp(line, key, n) == 0 && line[n] == '=') {
      const char *value = line + n + 1;
      len = strcspn(value, "\n");
      len = len < cap ? len : cap - 1;
      memcpy(out, value, len);
      break;
    }
  }
  out[len] = '\0';
}

int __sock_parse(const char *text, struct sockaddr_in *addr) {
  uint8_t bytes[4] = {0};
  char *end = (char *)text;
  if (*text == '*') {
    end++;
  } else {
    for (int i = 0; i < 4; i++) {
      const char *digits = end;
      unsigned long n = strtoul(digits, &end, 10);
      if (end == digits || n > 255 || *end != (i < 3 ? '.' : ':'))
        return 0;
      bytes[i] = (uint8_t)n;
      end += i < 3;
    }
  }
  if (*end != ':')
    return 0;
  memset(addr, 0, sizeof *addr);
  addr->sin_family = AF_INET;
  addr->sin_port = __builtin_bswap16((uint16_t)strtoul(end + 1, NULL, 10));
  memcpy(&addr->sin_addr, bytes, sizeof bytes);
  return 1;
}

/* An inherited descriptor is recognized by its path. */
struct __sock *__sock_get(int fd) {
  struct __sock *known = __sock_known(fd);
  if (known)
    return known;

  __stat_t st;
  if (fd < 0 || fd >= __SOCK_MAX_FDS ||
      (__fstat((uint32_t)fd, &st) < 0 && errno == EBADF)) {
    errno = EBADF;
    return NULL;
  }
  char link[40], path[__PATH_MAX];
  __join_num(link, "/proc/self/fd/", (unsigned)fd, "");
  int64_t n = __readsym(link, path);
  path[n > 0 && n < __PATH_MAX ? n : 0] = '\0';

  static const char prefix[] = __NETD "/";
  const char *name = path + sizeof prefix - 1;
  struct __sock s = {0};
  if (strncmp(path, prefix, sizeof prefix - 1) == 0) {
    if (strncmp(name, "tcp/", 4) == 0)
      s.type = SOCK_STREAM;
    else if (strncmp(name, "udp/", 4) == 0)
      s.type = SOCK_DGRAM;
  }
  char *end = NULL;
  if (s.type)
    s.id = (uint32_t)strtoul(name + 4, &end, 10);
  if (!end || end == name + 4 || strcmp(end, "/data") != 0) {
    errno = ENOTSOCK;
    return NULL;
  }

  char text[__SOCK_TEXT_MAX], value[32];
  if (s.type == SOCK_DGRAM) {
    if (__sock_status(&s, text) < 0)
      return NULL;
    __sock_field(text, "state", value, sizeof value);
    if (strcmp(value, "announced") == 0)
      s.flags |= __SOCK_ANNOUNCED;
    __sock_field(text, "remote", value, sizeof value);
    if (__sock_parse(value, &s.peer))
      s.flags |= __SOCK_CONNECTED;
  }
  __sock_set(fd, &s);
  return &sockets[fd];
}

int __sock_announce(struct __sock *s) {
  if (s->flags & (__SOCK_ANNOUNCED | __SOCK_CONNECTED))
    return 0;
  if (__sock_command(s, "announce=0") < 0)
    return -1;
  s->flags |= __SOCK_ANNOUNCED;
  __sock_share(s);
  return 0;
}

int __sock_wait(int fd, const struct __sock *s, short events, int flags) {
  uint32_t ms = events == POLLIN ? s->recv_ms : s->send_ms;
  int nonblock = s->flags & __SOCK_NONBLOCK || flags & MSG_DONTWAIT;
  if (!nonblock && !ms)
    return 0;
  struct pollfd p = {.fd = fd, .events = events};
  int64_t ready = __poll(&p, 1, nonblock ? 0 : ms);
  if (ready < 0)
    return -1;
  if (ready == 0) {
    errno = EAGAIN;
    return -1;
  }
  return 0;
}

/* Maps errors of netd to socket errors. */
static ssize_t fail(const struct __sock *s) {
  if (errno == EIO)
    errno = s->type == SOCK_STREAM ? ECONNRESET : ENETUNREACH;
  else if (errno == EINVAL || errno == ENOENT)
    errno = ENOTCONN;
  else if (errno == ENOSPC)
    errno = ENOBUFS;
  return -1;
}

static ssize_t recv_stream(int fd, const struct __sock *s, char *buf,
                           size_t len, int flags) {
  size_t done = 0;
  while (done < len) {
    int64_t n = __sock_wait(fd, s, POLLIN, flags);
    if (n == 0) {
      n = __read((uint32_t)fd, buf + done, len - done, __CURRENT_OFFSET);
      if (n < 0)
        fail(s);
    }
    if (n < 0)
      return done ? (ssize_t)done : -1;
    done += (size_t)n;
    if (n == 0 || !(flags & MSG_WAITALL))
      break;
  }
  return (ssize_t)done;
}

static ssize_t recv_datagram(int fd, struct __sock *s, void *buf, size_t len,
                             int flags, struct sockaddr_in *from,
                             int *out_flags) {
  if (__sock_announce(s) < 0)
    return fail(s);
  if (__sock_wait(fd, s, POLLIN, flags) < 0)
    return -1;

  size_t header = s->flags & __SOCK_ANNOUNCED ? PEER_HEADER : 0;
  /* One extra byte, to detect truncation. */
  size_t cap = header + (len < MAX_DATAGRAM ? len + 1 : MAX_DATAGRAM);
  uint8_t small[SMALL_DATAGRAM];
  uint8_t *data = cap <= sizeof small ? small : malloc(cap);
  if (!data)
    return -1;
  ssize_t n = __read((uint32_t)fd, data, cap, __CURRENT_OFFSET);
  if (n < 0) {
    fail(s);
  } else if ((size_t)n < header) {
    errno = EIO;
    n = -1;
  } else {
    n -= (ssize_t)header;
    if ((size_t)n > len) {
      n = (ssize_t)len;
      *out_flags |= MSG_TRUNC;
    }
    memcpy(buf, data + header, (size_t)n);
    if (from && header) {
      memset(from, 0, sizeof *from);
      from->sin_family = AF_INET;
      memcpy(&from->sin_addr, data + 12, 4);
      memcpy(&from->sin_port, data + 16, 2);
    } else if (from) {
      *from = s->peer;
    }
  }
  if (data != small) {
    int saved = errno;
    free(data);
    errno = saved;
  }
  return n;
}

ssize_t __sock_recv(int fd, struct __sock *s, void *buf, size_t len, int flags,
                    struct sockaddr_in *from, int *out_flags) {
  if (flags & ~(MSG_DONTWAIT | MSG_WAITALL | MSG_NOSIGNAL)) {
    errno = EOPNOTSUPP;
    return -1;
  }
  if (s->flags & __SOCK_RD_SHUT)
    return 0;
  if (s->type == SOCK_STREAM)
    return recv_stream(fd, s, buf, len, flags);
  return recv_datagram(fd, s, buf, len, flags, from, out_flags);
}

static ssize_t send_stream(int fd, const struct __sock *s, const char *buf,
                           size_t len, int flags) {
  size_t done = 0;
  while (done < len) {
    int64_t n = __sock_wait(fd, s, POLLOUT, flags);
    if (n == 0) {
      n = __write((uint32_t)fd, buf + done, len - done, __CURRENT_OFFSET);
      if (n < 0)
        fail(s);
    }
    if (n < 0)
      return done ? (ssize_t)done : -1;
    done += (size_t)n;
  }
  return (ssize_t)done;
}

static ssize_t send_datagram(int fd, struct __sock *s, const void *buf,
                             size_t len, int flags,
                             const struct sockaddr_in *to) {
  if (len > MAX_DATAGRAM) {
    errno = EMSGSIZE;
    return -1;
  }
  if (s->flags & __SOCK_CONNECTED) {
    if (to && (to->sin_port != s->peer.sin_port ||
               to->sin_addr.s_addr != s->peer.sin_addr.s_addr)) {
      errno = EISCONN;
      return -1;
    }
    if (__sock_wait(fd, s, POLLOUT, flags) < 0)
      return -1;
    int64_t n = __write((uint32_t)fd, buf, len, __CURRENT_OFFSET);
    return n < 0 ? fail(s) : (ssize_t)n;
  }
  if (!to) {
    errno = EDESTADDRREQ;
    return -1;
  }
  if (!to->sin_port) {
    errno = EINVAL;
    return -1;
  }
  if (__sock_announce(s) < 0)
    return fail(s);
  if (__sock_wait(fd, s, POLLOUT, flags) < 0)
    return -1;

  uint8_t small[SMALL_DATAGRAM];
  size_t total = PEER_HEADER + len;
  uint8_t *data = total <= sizeof small ? small : malloc(total);
  if (!data)
    return -1;
  memset(data, 0, 10);
  memset(data + 10, 0xff, 2);
  memcpy(data + 12, &to->sin_addr, 4);
  memcpy(data + 16, &to->sin_port, 2);
  memcpy(data + PEER_HEADER, buf, len);
  int64_t n = __write((uint32_t)fd, data, total, __CURRENT_OFFSET);
  if (n < 0)
    fail(s);
  if (data != small) {
    int saved = errno;
    free(data);
    errno = saved;
  }
  return n < 0 ? -1 : (ssize_t)len;
}

/* A closed peer only gives EPIPE: there is no SIGPIPE to suppress. */
ssize_t __sock_send(int fd, struct __sock *s, const void *buf, size_t len,
                    int flags, const struct sockaddr_in *to) {
  if (flags & ~(MSG_DONTWAIT | MSG_NOSIGNAL)) {
    errno = EOPNOTSUPP;
    return -1;
  }
  if (s->flags & __SOCK_WR_SHUT) {
    errno = EPIPE;
    return -1;
  }
  if (s->type == SOCK_STREAM)
    return send_stream(fd, s, buf, len, flags);
  return send_datagram(fd, s, buf, len, flags, to);
}
