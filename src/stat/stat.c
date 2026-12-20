#include "internal/syscall.h"
#include "unistd/internal.h"
#include <dirent.h>
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void convert(const __stat_t *k, struct stat *out) {
  static const mode_t types[] = {
      [__KIND_FILE] = S_IFREG,    [__KIND_DIR] = S_IFDIR,
      [__KIND_SYMLINK] = S_IFLNK, [__KIND_ATTACHMENT] = S_IFREG,
      [__KIND_DEVICE] = S_IFCHR,  [__KIND_PIPE] = S_IFIFO,
  };
  memset(out, 0, sizeof *out);
  out->st_dev = k->dev;
  out->st_ino = k->ino;
  out->st_mode = k->mode;
  if (k->kind < sizeof types / sizeof *types)
    out->st_mode |= types[k->kind];
  out->st_nlink = k->nlink;
  out->st_uid = k->uid;
  out->st_gid = k->gid;
  out->st_size = (off_t)k->size;
  out->st_blksize = 4096;
  out->st_blocks = (blkcnt_t)((k->size + 511) / 512);
  out->st_atim.tv_sec = out->st_mtim.tv_sec = (time_t)k->mtime;
  out->st_ctim.tv_sec = (time_t)(k->ctime ? k->ctime : k->mtime);
}

int stat(const char *restrict path, struct stat *restrict buf) {
  __stat_t k;
  if (__stat(path, &k) < 0)
    return -1;
  convert(&k, buf);
  return 0;
}

int fstat(int fd, struct stat *buf) {
  __stat_t k;
  int saved = errno;
  if (__fstat((uint32_t)fd, &k) < 0) {
    if (errno != EINVAL) /* EINVAL: a pipe, which has no node */
      return -1;
    errno = saved;
    memset(buf, 0, sizeof *buf);
    buf->st_mode = S_IFIFO | S_IRUSR | S_IWUSR;
    buf->st_nlink = 1;
    buf->st_blksize = 4096;
    return 0;
  }
  convert(&k, buf);
  /* The kernel reports the console as a plain file. */
  if (isatty(fd))
    buf->st_mode = (buf->st_mode & ~S_IFMT) | S_IFCHR;
  errno = saved;
  return 0;
}

static void link_identity(const char *path, struct stat *buf) {
  char dir[__PATH_MAX];
  size_t len = strlen(path);
  if (len >= sizeof dir)
    return;
  memcpy(dir, path, len + 1);

  char *slash = strrchr(dir, '/');
  const char *name = path + (slash ? slash - dir + 1 : 0);
  if (!slash)
    strcpy(dir, ".");
  else
    slash[slash == dir] = '\0'; /* keep the root's slash */

  struct stat parent;
  if (stat(dir, &parent) < 0)
    return;
  buf->st_dev = parent.st_dev;
  buf->st_uid = parent.st_uid;
  buf->st_gid = parent.st_gid;

  DIR *d = opendir(dir);
  if (!d)
    return;
  for (struct dirent *e; (e = readdir(d));) {
    if (strcmp(e->d_name, name) == 0) {
      buf->st_ino = e->d_ino;
      break;
    }
  }
  closedir(d);
}

int lstat(const char *restrict path, struct stat *restrict buf) {
  char target[__PATH_MAX];
  int saved = errno;
  int64_t n = __readsym(path, target);
  errno = saved;
  if (n < 0)
    return stat(path, buf);

  memset(buf, 0, sizeof *buf);
  buf->st_mode = S_IFLNK | 0777;
  buf->st_nlink = 1;
  buf->st_size = (off_t)n;
  buf->st_blksize = 4096;
  link_identity(path, buf);
  errno = saved;
  return 0;
}

int chmod(const char *path, mode_t mode) {
  __stat_changes_t c = {.mask = __SETSTAT_MODE, .mode = mode & 0777};
  return __setstat(path, &c) < 0 ? -1 : 0;
}

int fchmod(int fd, mode_t mode) {
  __stat_t k;
  if (__fstat((uint32_t)fd, &k) < 0)
    return -1;
  char path[32];
  __join_num(path, "/proc/self/fd/", (unsigned)fd, "");
  return chmod(path, mode);
}

static mode_t file_mask = 022;

mode_t umask(mode_t mask) {
  mode_t old = file_mask;
  file_mask = mask & 0777;
  return old;
}

int mkdir(const char *path, mode_t mode) {
  if (__create_dir(path) < 0)
    return -1;
  return chmod(path, mode & ~file_mask);
}

int mkfifo(const char *path, mode_t mode) {
  (void)path, (void)mode;
  errno = ENOSYS;
  return -1;
}

int mknod(const char *path, mode_t mode, dev_t dev) {
  (void)path, (void)mode, (void)dev;
  errno = ENOSYS;
  return -1;
}
