#include "internal/path.h"
#include "internal/socket.h"
#include "unistd/internal.h"
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CONS_PATH "/dev/cons"

/* "/proc/self/fd/<fd>". Stat and setstat follow it to the open file. */
static void fd_path(int fd, char out[32]) {
  __join_num(out, "/proc/self/fd/", (unsigned)fd, "");
}

/* ---------- terminal ---------- */

int isatty(int fd) {
  __stat_t st;
  if (fd < 0 || __fstat((uint32_t)fd, &st) < 0) {
    /* EINVAL: a pipe, which is open but has no node. */
    errno = fd >= 0 && errno == EINVAL ? ENOTTY : EBADF;
    return 0;
  }
  char link[32], target[sizeof CONS_PATH];
  int saved = errno;
  fd_path(fd, link);
  ssize_t n = readlink(link, target, sizeof target);
  errno = saved;
  if (n == sizeof CONS_PATH - 1 && memcmp(target, CONS_PATH, (size_t)n) == 0)
    return 1;
  errno = ENOTTY;
  return 0;
}

int ttyname_r(int fd, char *buf, size_t buflen) {
  int saved = errno;
  if (!isatty(fd)) {
    int err = errno;
    errno = saved;
    return err;
  }
  if (buflen < sizeof CONS_PATH)
    return ERANGE;
  memcpy(buf, CONS_PATH, sizeof CONS_PATH);
  return 0;
}

char *ttyname(int fd) {
  static char name[sizeof CONS_PATH];
  int err = ttyname_r(fd, name, sizeof name);
  if (err) {
    errno = err;
    return NULL;
  }
  return name;
}

char *ctermid(char *buf) {
  static char own[sizeof CONS_PATH];
  return memcpy(buf ? buf : own, CONS_PATH, sizeof CONS_PATH);
}

/* The console has no foreground process group. */
pid_t tcgetpgrp(int fd) {
  if (isatty(fd))
    errno = ENOSYS;
  return -1;
}

int tcsetpgrp(int fd, pid_t pgrp) {
  (void)pgrp;
  if (isatty(fd))
    errno = ENOSYS;
  return -1;
}

/* ---------- descriptors ---------- */

static int is_open(int fd) {
  __stat_t st;
  int saved = errno;
  int open = fd >= 0 && (__fstat((uint32_t)fd, &st) >= 0 || errno != EBADF);
  errno = saved;
  return open;
}

static int dup_via_ctrl(int from, int to) {
  int64_t ctrl = __open("/proc/self/ctrl", __OPEN_FLAG_WRITE);
  if (ctrl < 0)
    return -1;
  if (to < 0)
    to = (int)ctrl;

  char cmd[48];
  size_t n = __join_num(cmd, "dup ", (unsigned)from, " ");
  n += __join_num(cmd + n, "", (unsigned)to, "");

  int64_t r = __write((uint32_t)ctrl, cmd, n, __CURRENT_OFFSET);
  int saved = errno;
  if (r < 0 || to != (int)ctrl)
    __close((uint32_t)ctrl);
  if (r >= 0)
    __sock_dup(from, to);
  errno = saved;
  return r < 0 ? -1 : to;
}

/* Only the kernel picks free descriptors, so threads never get the same one. */
static int dup_from(int fd, int min) {
  int copy = dup_via_ctrl(fd, -1);
  if (copy < 0 || copy >= min)
    return copy;
  int higher = dup_from(fd, min);
  int saved = errno;
  close(copy);
  errno = saved;
  return higher;
}

int dup(int fd) {
  if (!is_open(fd)) {
    errno = EBADF;
    return -1;
  }
  return dup_via_ctrl(fd, -1);
}

int dup2(int fd, int fd2) {
  if (!is_open(fd) || fd2 < 0 || fd2 >= getdtablesize()) {
    errno = EBADF;
    return -1;
  }
  return fd == fd2 ? fd2 : dup_via_ctrl(fd, fd2);
}

static int file_flags(int fd) {
  char text[4096];
  if (__read_text("/proc/self/fdflags", text, sizeof text) < 0)
    return -1;
  for (const char *line = text; line && *line;) {
    char *end;
    if (strtol(line, &end, 10) == fd)
      return (int)strtol(end, NULL, 10);
    line = strchr(end, '\n');
    if (line)
      line++;
  }
  errno = EBADF;
  return -1;
}

int fcntl(int fd, int cmd, ...) {
  va_list ap;
  va_start(ap, cmd);
  int arg = cmd == F_GETFD || cmd == F_GETFL ? 0 : va_arg(ap, int);
  va_end(ap);

  if (!is_open(fd)) {
    errno = EBADF;
    return -1;
  }
  switch (cmd) {
  case F_DUPFD:
  case F_DUPFD_CLOEXEC: {
    if (arg < 0 || arg >= getdtablesize()) {
      errno = EINVAL;
      return -1;
    }
    int copy = dup_from(fd, arg);
    if (copy >= 0 && cmd == F_DUPFD_CLOEXEC &&
        __fdflags((uint32_t)copy, FD_CLOEXEC) < 0)
      return -1;
    return copy;
  }
  case F_GETFD:
    return (int)__fdflags((uint32_t)fd, UINT64_MAX);
  case F_SETFD:
    return __fdflags((uint32_t)fd, (uint64_t)arg) < 0 ? -1 : 0;
  case F_GETFL: {
    int flags = file_flags(fd);
    struct __sock *s = __sock_known(fd);
    if (flags >= 0 && s && s->flags & __SOCK_NONBLOCK)
      flags |= O_NONBLOCK;
    return flags;
  }
  case F_SETFL: {
    int flags = file_flags(fd);
    if (flags < 0)
      return -1;
    struct __sock *s = __sock_get(fd);
    if (s) {
      s->flags &= ~(uint32_t)__SOCK_NONBLOCK;
      if (arg & O_NONBLOCK)
        s->flags |= __SOCK_NONBLOCK;
      __sock_share(s);
      return 0;
    }
    /* The kernel cannot change flags, and only sockets can be non-blocking. */
    if (arg & O_NONBLOCK || (arg & O_APPEND) != (flags & O_APPEND)) {
      errno = EINVAL;
      return -1;
    }
    return 0;
  }
  default:
    errno = EINVAL;
    return -1;
  }
}

int pipe2(int fd[2], int flags) {
  if (flags & ~O_CLOEXEC) {
    errno = EINVAL;
    return -1;
  }
  uint32_t fds[2];
  if (__pipe(fds, (uint32_t)flags) < 0)
    return -1;
  fd[0] = (int)fds[0];
  fd[1] = (int)fds[1];
  return 0;
}

int pipe(int fd[2]) { return pipe2(fd, 0); }

ssize_t pread(int fd, void *buf, size_t len, off_t offset) {
  if (offset < 0) {
    errno = EINVAL;
    return -1;
  }
  return (ssize_t)__read((uint32_t)fd, buf, len, (uint64_t)offset);
}

ssize_t pwrite(int fd, const void *buf, size_t len, off_t offset) {
  if (offset < 0) {
    errno = EINVAL;
    return -1;
  }
  return (ssize_t)__write((uint32_t)fd, buf, len, (uint64_t)offset);
}

int fsync(int fd) { return __fsync((uint32_t)fd) < 0 ? -1 : 0; }
int fdatasync(int fd) { return fsync(fd); }
void sync(void) {} /* The kernel has nothing to flush everything with. */

int lockf(int fd, int cmd, off_t len) {
  (void)fd, (void)cmd, (void)len;
  errno = ENOSYS;
  return -1;
}

/* ---------- working directory ---------- */

int chdir(const char *path) {
  if (!*path) { /* an empty write would not reach /proc */
    errno = ENOENT;
    return -1;
  }
  int64_t fd = __open("/proc/self/cwd", __OPEN_FLAG_WRITE);
  if (fd < 0)
    return -1;
  int64_t r = __write((uint32_t)fd, path, strlen(path), __CURRENT_OFFSET);
  int saved = errno;
  __close((uint32_t)fd);
  errno = saved;
  return r < 0 ? -1 : 0;
}

int fchdir(int fd) {
  __stat_t st;
  if (__fstat((uint32_t)fd, &st) < 0)
    return -1;
  if (st.kind != __KIND_DIR) {
    errno = ENOTDIR;
    return -1;
  }
  char link[32], target[__PATH_MAX];
  fd_path(fd, link);
  ssize_t n = readlink(link, target, sizeof target - 1);
  if (n < 0)
    return -1;
  target[n] = '\0';
  return chdir(target);
}

char *getcwd(char *buf, size_t size) {
  char cwd[__PATH_MAX];
  long n = __getcwd(cwd);
  if (n < 0)
    return NULL;
  if (buf && !size) {
    errno = EINVAL;
    return NULL;
  }
  if (size && (size_t)n >= size) {
    errno = ERANGE;
    return NULL;
  }
  if (!buf && !(buf = malloc(size ? size : (size_t)n + 1)))
    return NULL;
  return memcpy(buf, cwd, (size_t)n + 1);
}

char *getwd(char *buf) { return getcwd(buf, __PATH_MAX); }

int chroot(const char *path) {
  (void)path;
  errno = ENOSYS;
  return -1;
}

/* ---------- metadata ---------- */

int access(const char *path, int amode) {
  if (amode & ~(R_OK | W_OK | X_OK)) {
    errno = EINVAL;
    return -1;
  }
  __stat_t st;
  if (__stat(path, &st) < 0)
    return -1;
  if (amode == F_OK)
    return 0;

  uint32_t bits = st.mode;
  if (st.uid == getuid())
    bits >>= 6;
  else if (__in_group(st.gid))
    bits >>= 3;
  if (((unsigned)amode & bits) != (unsigned)amode) {
    errno = EACCES;
    return -1;
  }
  return 0;
}

static __stat_changes_t owner_changes(uid_t owner, gid_t group) {
  __stat_changes_t c = {.uid = owner, .gid = group};
  if (owner != (uid_t)-1)
    c.mask |= __SETSTAT_UID;
  if (group != (gid_t)-1)
    c.mask |= __SETSTAT_GID;
  return c;
}

int chown(const char *path, uid_t owner, gid_t group) {
  __stat_changes_t c = owner_changes(owner, group);
  return __setstat(path, &c) < 0 ? -1 : 0;
}

int fchown(int fd, uid_t owner, gid_t group) {
  if (!is_open(fd)) {
    errno = EBADF;
    return -1;
  }
  char path[32];
  fd_path(fd, path);
  return chown(path, owner, group);
}

/* setstat always follows symlinks. */
int lchown(const char *path, uid_t owner, gid_t group) {
  (void)path, (void)owner, (void)group;
  errno = ENOSYS;
  return -1;
}

int truncate(const char *path, off_t length) {
  if (length < 0) {
    errno = EINVAL;
    return -1;
  }
  __stat_changes_t c = {.mask = __SETSTAT_SIZE, .size = (uint64_t)length};
  return __setstat(path, &c) < 0 ? -1 : 0;
}

int ftruncate(int fd, off_t length) {
  if (!is_open(fd)) {
    errno = EBADF;
    return -1;
  }
  char path[32];
  fd_path(fd, path);
  return truncate(path, length);
}

/* ---------- links and removal ---------- */

int link(const char *path1, const char *path2) {
  (void)path1, (void)path2;
  errno = ENOSYS;
  return -1;
}

int symlink(const char *path1, const char *path2) {
  return __create_symlink(path2, path1) < 0 ? -1 : 0;
}

ssize_t readlink(const char *path, char *buf, size_t bufsiz) {
  char target[__PATH_MAX];
  int64_t n = __readsym(path, target);
  if (n < 0)
    return -1;
  if ((size_t)n > bufsiz)
    n = (int64_t)bufsiz;
  memcpy(buf, target, (size_t)n);
  return (ssize_t)n;
}

/* stat follows symlinks, so a "directory" may be a link to one. */
static int is_symlink(const char *path) {
  char c;
  int saved = errno;
  int link = readlink(path, &c, 1) >= 0;
  errno = saved;
  return link;
}

int unlink(const char *path) {
  __stat_t st;
  int saved = errno;
  if (__stat(path, &st) >= 0 && st.kind == __KIND_DIR && !is_symlink(path)) {
    errno = EISDIR;
    return -1;
  }
  errno = saved; /* a dangling link fails stat but can be removed */
  return __remove(path) < 0 ? -1 : 0;
}

int rmdir(const char *path) {
  __stat_t st;
  if (__stat(path, &st) < 0)
    return -1;
  if (st.kind != __KIND_DIR || is_symlink(path)) {
    errno = ENOTDIR;
    return -1;
  }
  return __remove(path) < 0 ? -1 : 0;
}
