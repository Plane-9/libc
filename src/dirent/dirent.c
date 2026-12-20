#include "internal/syscall.h"
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct __DIR {
  int fd;
  long pos;
  size_t at, count;
  struct dirent entry;
  __dirent_t buf[8];
};

DIR *fdopendir(int fd) {
  __stat_t st;
  if (__fstat((uint32_t)fd, &st) < 0)
    return NULL;
  if (st.kind != __KIND_DIR) {
    errno = ENOTDIR;
    return NULL;
  }
  DIR *d = calloc(1, sizeof *d);
  if (!d)
    return NULL;
  d->fd = fd;
  off_t pos = lseek(fd, 0, SEEK_CUR);
  d->pos = pos > 0 ? pos : 0;
  return d;
}

DIR *opendir(const char *path) {
  int64_t fd = __open(path, __OPEN_FLAG_READ);
  if (fd < 0)
    return NULL;
  DIR *d = fdopendir((int)fd);
  if (!d) {
    int saved = errno;
    __close((uint32_t)fd);
    errno = saved;
  }
  return d;
}

struct dirent *readdir(DIR *d) {
  static const unsigned char types[] = {
      [__KIND_FILE] = DT_REG,    [__KIND_DIR] = DT_DIR,
      [__KIND_SYMLINK] = DT_LNK, [__KIND_ATTACHMENT] = DT_REG,
      [__KIND_DEVICE] = DT_CHR,  [__KIND_PIPE] = DT_FIFO,
  };
  if (d->at == d->count) {
    int64_t n =
        __read((uint32_t)d->fd, d->buf, sizeof d->buf, __CURRENT_OFFSET);
    if (n <= 0)
      return NULL; /* errno is left alone at the end */
    d->at = 0;
    d->count = (size_t)n / sizeof *d->buf;
    if (!d->count)
      return NULL;
  }
  const __dirent_t *k = &d->buf[d->at++];
  d->pos += sizeof *k;

  size_t len = k->name_len < NAME_MAX ? k->name_len : NAME_MAX;
  d->entry.d_ino = k->ino;
  d->entry.d_type =
      k->kind < sizeof types ? types[k->kind] : (unsigned char)DT_UNKNOWN;
  memcpy(d->entry.d_name, k->name, len);
  d->entry.d_name[len] = '\0';
  return &d->entry;
}

int closedir(DIR *d) {
  int r = close(d->fd);
  free(d);
  return r;
}

void seekdir(DIR *d, long pos) {
  if (lseek(d->fd, pos, SEEK_SET) < 0)
    return;
  d->pos = pos;
  d->at = d->count = 0;
}

void rewinddir(DIR *d) { seekdir(d, 0); }
long telldir(DIR *d) { return d->pos; }
int dirfd(DIR *d) { return d->fd; }

int alphasort(const struct dirent **a, const struct dirent **b) {
  return strcoll((*a)->d_name, (*b)->d_name);
}

int scandir(const char *path, struct dirent ***list,
            int (*filter)(const struct dirent *),
            int (*compare)(const struct dirent **, const struct dirent **)) {
  DIR *d = opendir(path);
  if (!d)
    return -1;

  struct dirent **items = NULL;
  size_t n = 0, cap = 0;
  int saved = errno;
  errno = 0;
  for (struct dirent *e; (e = readdir(d)); errno = 0) {
    if (filter && !filter(e))
      continue;
    if (n == cap) {
      size_t wanted = cap ? cap * 2 : 16;
      struct dirent **grown = realloc(items, wanted * sizeof *items);
      if (!grown)
        break;
      items = grown;
      cap = wanted;
    }
    if (!(items[n] = malloc(sizeof *e)))
      break;
    memcpy(items[n++], e, sizeof *e);
  }

  int err = errno;
  closedir(d);
  if (err) {
    while (n)
      free(items[--n]);
    free(items);
    errno = err;
    return -1;
  }
  errno = saved;
  if (compare && n)
    qsort(items, n, sizeof *items,
          (int (*)(const void *, const void *))compare);
  *list = items;
  return (int)n;
}
