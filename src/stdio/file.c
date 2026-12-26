#include "internal/lock.h"
#include "internal/syscall.h"
#include "unistd/internal.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum {
  F_CANREAD = 1,
  F_CANWRITE = 2,
  F_EOF = 4,
  F_ERR = 8,
  F_OWNBUF = 16,
  F_STATIC = 32,
  F_NOSEEK = 64,
  F_APPEND = 128,
};

struct FILE {
  uint32_t fd;
  uint32_t flags;
  int buffering_mode;

  uint8_t *buf;
  size_t buf_size;
  size_t rpos, rend;
  size_t wpos;
  uint64_t off;
  uint8_t unbuf[1];

  FILE *prev, *next;
  __rlock_t lock;
};

static FILE *open_files;
static __lock_t list_lock;

void flockfile(FILE *f) { __rlock(&f->lock); }
int ftrylockfile(FILE *f) { return __rtrylock(&f->lock) ? 0 : -1; }
void funlockfile(FILE *f) { __runlock(&f->lock); }

void __stdio_fork_lock(void) { __lock(&list_lock); }

void __stdio_fork_unlock(int child) {
  if (child) /* the owners of stream locks may be gone */
    for (FILE *f = open_files; f; f = f->next)
      f->lock = (__rlock_t){0};
  __unlock(&list_lock);
}

static void list_add(FILE *f) {
  __lock(&list_lock);
  f->prev = NULL;
  f->next = open_files;
  if (open_files)
    open_files->prev = f;
  open_files = f;
  __unlock(&list_lock);
}

static void list_remove(FILE *f) {
  __lock(&list_lock);
  if (f->prev)
    f->prev->next = f->next;
  else
    open_files = f->next;
  if (f->next)
    f->next->prev = f->prev;
  __unlock(&list_lock);
}

static FILE __stdin = {.fd = 0,
                       .flags = F_CANREAD | F_STATIC | F_NOSEEK,
                       .buffering_mode = _IOFBF};
static FILE __stdout = {.fd = 1,
                        .flags = F_CANWRITE | F_STATIC | F_NOSEEK,
                        .buffering_mode = _IOFBF};
static FILE __stderr = {.fd = 2,
                        .flags = F_CANWRITE | F_STATIC | F_NOSEEK,
                        .buffering_mode = _IONBF};
FILE *stdin = &__stdin, *stdout = &__stdout, *stderr = &__stderr;

void __init_stdio(void) {
  __stdout.buffering_mode = isatty(1) ? _IOLBF : _IOFBF;
  list_add(&__stdin);
  list_add(&__stdout);
  list_add(&__stderr);
}

void __exit_stdio(void) { fflush(NULL); }

static int refresh_size(FILE *f) {
  int saved = errno;
  __stat_t st;
  int r = __fstat(f->fd, &st);
  if (r >= 0)
    f->off = st.size;
  errno = saved;
  return r < 0 ? -1 : 0;
}

static int64_t raw_write(FILE *f, const void *p, size_t n) {
  int64_t r = __write(f->fd, p, n, __CURRENT_OFFSET);
  if (r > 0) {
    if (f->flags & F_APPEND)
      refresh_size(f);
    else
      f->off += (uint64_t)r;
  }
  return r;
}

static int raw_seek(FILE *f, uint64_t pos) {
  if (__seek(f->fd, (int64_t)pos, SEEK_SET) < 0)
    return -1;
  f->off = pos;
  return 0;
}

/* ---------- buffering ---------- */

static int ensure_buf(FILE *f) {
  if (f->buf)
    return 0;
  if (f->buffering_mode != _IONBF) {
    f->buf = malloc(BUFSIZ);
    if (f->buf) {
      f->buf_size = BUFSIZ;
      f->flags |= F_OWNBUF;
      return 0;
    }
    f->buffering_mode = _IONBF; /* degrade instead of failing */
  }
  f->buf = f->unbuf;
  f->buf_size = 1;
  return 0;
}

static int flush_write(FILE *f) {
  size_t done = 0;
  while (done < f->wpos) {
    int64_t n = raw_write(f, f->buf + done, f->wpos - done);
    if (n < 0 && errno == EINTR)
      continue;
    if (n <= 0) {
      f->flags |= F_ERR;
      f->wpos = 0;
      return EOF;
    }
    done += (size_t)n;
  }
  f->wpos = 0;
  return 0;
}

static void drop_read(FILE *f) {
  size_t unread = f->rend - f->rpos;
  if (unread && !(f->flags & F_NOSEEK) && f->off >= unread)
    raw_seek(f, f->off - unread);
  f->rpos = f->rend = 0;
}

static int fill_read(FILE *f) {
  ensure_buf(f);
  if (f == stdin && !ftrylockfile(&__stdout)) {
    if (__stdout.wpos)
      flush_write(&__stdout); /* prompt before input */
    funlockfile(&__stdout);
  }
  for (;;) {
    int64_t n = __read(f->fd, f->buf, f->buf_size, __CURRENT_OFFSET);
    if (n < 0 && errno == EINTR)
      continue;
    if (n < 0) {
      f->flags |= F_ERR;
      return EOF;
    }
    if (n == 0) {
      f->flags |= F_EOF;
      return EOF;
    }
    f->rpos = 0;
    f->rend = (size_t)n;
    f->off += (uint64_t)n;
    return 0;
  }
}

static size_t write_unlocked(const void *restrict ptr, size_t size,
                             size_t nmemb, FILE *restrict f) {
  if (size == 0 || nmemb == 0)
    return 0;
  if (nmemb > SIZE_MAX / size) {
    errno = EOVERFLOW;
    return 0;
  }
  size_t total = size * nmemb;

  if (!(f->flags & F_CANWRITE)) {
    errno = EBADF;
    f->flags |= F_ERR;
    return 0;
  }
  if (f->rend)
    drop_read(f);

  const uint8_t *p = ptr;
  size_t left = total;

  if (f->buffering_mode == _IONBF) {
    while (left) {
      int64_t n = raw_write(f, p, left);
      if (n < 0 && errno == EINTR)
        continue;
      if (n <= 0) {
        f->flags |= F_ERR;
        break;
      }
      p += n;
      left -= (size_t)n;
    }
    return (total - left) / size;
  }

  ensure_buf(f);
  int newline = f->buffering_mode == _IOLBF && memchr(p, '\n', total);
  while (left) {
    size_t room = f->buf_size - f->wpos;
    size_t n = left < room ? left : room;
    memcpy(f->buf + f->wpos, p, n);
    f->wpos += n;
    p += n;
    left -= n;
    if (f->wpos == f->buf_size && flush_write(f) == EOF)
      break;
  }
  if (left == 0 && newline)
    flush_write(f);
  return (total - left) / size;
}

int fputc(int c, FILE *f) {
  unsigned char ch = (unsigned char)c;
  return fwrite(&ch, 1, 1, f) == 1 ? ch : EOF;
}

static int getc_locked(FILE *f) {
  if (!(f->flags & F_CANREAD)) {
    errno = EBADF;
    f->flags |= F_ERR;
    return EOF;
  }
  if (f->wpos && flush_write(f) == EOF)
    return EOF;
  if (f->rpos == f->rend && fill_read(f) == EOF)
    return EOF;
  return f->buf[f->rpos++];
}

static size_t read_unlocked(void *restrict ptr, size_t size, size_t nmemb,
                            FILE *restrict f) {
  if (size == 0 || nmemb == 0)
    return 0;
  if (nmemb > SIZE_MAX / size) {
    errno = EOVERFLOW;
    return 0;
  }
  size_t total = size * nmemb, got = 0;
  uint8_t *p = ptr;

  if (!(f->flags & F_CANREAD)) {
    errno = EBADF;
    f->flags |= F_ERR;
    return 0;
  }
  if (f->wpos && flush_write(f) == EOF)
    return 0;

  while (got < total) {
    if (f->rpos == f->rend && fill_read(f) == EOF)
      break;
    size_t n = f->rend - f->rpos;
    if (n > total - got)
      n = total - got;
    memcpy(p + got, f->buf + f->rpos, n);
    f->rpos += n;
    got += n;
  }
  return got / size;
}

static int unget_locked(int c, FILE *f) {
  if (c == EOF || !(f->flags & F_CANREAD))
    return EOF;
  if (f->wpos && flush_write(f) == EOF)
    return EOF;
  ensure_buf(f);
  if (f->rpos == 0) {
    if (f->rend != 0)
      return EOF;          /* buffer full of unread data: no room */
    f->rpos = f->rend = 1; /* empty buffer: make room for one byte */
  }
  f->buf[--f->rpos] = (uint8_t)c;
  f->flags &= ~F_EOF;
  return (unsigned char)c;
}

static int flush_locked(FILE *f) {
  if (f->wpos)
    return flush_write(f);
  drop_read(f); /* input stream: seek back over what was buffered */
  return 0;
}

int fflush(FILE *f) {
  int r = 0;
  if (f) {
    flockfile(f);
    r = flush_locked(f);
    funlockfile(f);
    return r;
  }
  /* The output of every open stream. One without any is not locked, as its
   * lock may be held by a blocked read. */
  __lock(&list_lock);
  for (FILE *o = open_files; o; o = o->next) {
    if (!__atomic_load_n(&o->wpos, __ATOMIC_RELAXED))
      continue;
    flockfile(o);
    if (o->wpos && flush_write(o) == EOF)
      r = EOF;
    funlockfile(o);
  }
  __unlock(&list_lock);
  return r;
}

/* ---------- positioning ---------- */

static long long logical_pos(FILE *f) {
  if (f->wpos)
    return (long long)(f->off + f->wpos);
  size_t unread = f->rend - f->rpos;
  return f->off >= unread ? (long long)(f->off - unread) : 0;
}

static int seek_locked(FILE *f, long offset, int whence) {
  if (f->wpos && flush_write(f) == EOF)
    return -1;
  if (f->flags & F_NOSEEK) {
    errno = ESPIPE;
    return -1;
  }

  long long target;
  switch (whence) {
  case SEEK_SET:
    target = offset;
    break;
  case SEEK_CUR:
    target = logical_pos(f) + offset;
    break;
  case SEEK_END: {
    __stat_t st;
    if (__fstat(f->fd, &st) < 0)
      return -1;
    target = (long long)st.size + offset;
    break;
  }
  default:
    errno = EINVAL;
    return -1;
  }
  if (target < 0) {
    errno = EINVAL;
    return -1;
  }

  f->rpos = f->rend = 0;
  if (raw_seek(f, (uint64_t)target) < 0)
    return -1;
  f->flags &= ~F_EOF;
  return 0;
}

static long tell_locked(FILE *f) {
  if (f->flags & F_NOSEEK) {
    errno = ESPIPE;
    return -1;
  }
  return (long)logical_pos(f);
}

void rewind(FILE *f) {
  fseek(f, 0, SEEK_SET);
  f->flags &= ~F_ERR;
}

static int getpos_locked(FILE *restrict f, fpos_t *restrict pos) {
  if (f->flags & F_NOSEEK) {
    errno = ESPIPE;
    return -1;
  }
  *pos = logical_pos(f);
  return 0;
}

int fsetpos(FILE *f, const fpos_t *pos) {
  if (*pos < 0 || *pos > LONG_MAX) {
    errno = EINVAL;
    return -1;
  }
  return fseek(f, (long)*pos, SEEK_SET);
}

int feof(FILE *f) { return (f->flags & F_EOF) != 0; }
int ferror(FILE *f) { return (f->flags & F_ERR) != 0; }
void clearerr(FILE *f) { f->flags &= ~(F_EOF | F_ERR); }
void __fseterr(FILE *f) { f->flags |= F_ERR; }
int fileno(FILE *f) { return (int)f->fd; }

static int setvbuf_locked(FILE *restrict f, char *restrict buf, int mode,
                          size_t size) {
  if (mode != _IOFBF && mode != _IOLBF && mode != _IONBF)
    return -1;
  if (f->rpos != f->rend)
    return -1; /* unread input would be lost */
  if (f->wpos && flush_write(f) == EOF)
    return -1;

  if (f->flags & F_OWNBUF)
    free(f->buf);
  f->flags &= ~F_OWNBUF;
  f->buf = NULL;
  f->buf_size = 0;
  f->rpos = f->rend = 0;
  f->buffering_mode = mode;

  if (mode != _IONBF && size > 0) {
    if (buf) {
      f->buf = (uint8_t *)buf;
      f->buf_size = size;
    } else if ((f->buf = malloc(size))) {
      f->buf_size = size;
      f->flags |= F_OWNBUF;
    } /* on failure: lazy default */
  }
  return 0;
}

void setbuf(FILE *restrict f, char *restrict buf) {
  setvbuf(f, buf, buf ? _IOFBF : _IONBF, BUFSIZ);
}

static int parse_mode(const char *mode, uint32_t *open_flags,
                      uint32_t *fflags) {
  if (!mode)
    return -1;
  switch (*mode) {
  case 'r':
    *open_flags = __OPEN_FLAG_READ;
    *fflags = F_CANREAD;
    break;
  case 'w':
    *open_flags = __OPEN_FLAG_WRITE | __OPEN_FLAG_CREATE | __OPEN_FLAG_TRUNC;
    *fflags = F_CANWRITE;
    break;
  case 'a':
    *open_flags = __OPEN_FLAG_WRITE | __OPEN_FLAG_CREATE | __OPEN_FLAG_APPEND;
    *fflags = F_CANWRITE | F_APPEND;
    break;
  default:
    return -1;
  }
  if (strchr(mode, '+')) {
    *open_flags |= __OPEN_FLAG_READ | __OPEN_FLAG_WRITE;
    *fflags |= F_CANREAD | F_CANWRITE;
  }
  if (*mode == 'w' && strchr(mode, 'x'))
    *open_flags |= __OPEN_FLAG_EXCL;
  if (strchr(mode, 'e'))
    *open_flags |= __OPEN_FLAG_CLOEXEC;
  return 0;
}

static FILE *make_file(uint32_t fd, uint32_t fflags) {
  FILE *f = calloc(1, sizeof *f);
  if (!f)
    return NULL;
  f->fd = fd;
  f->flags = fflags;

  int tty = isatty((int)fd);
  f->buffering_mode = tty ? _IOLBF : _IOFBF;

  __stat_t st;
  if (tty || __fstat(fd, &st) < 0 || st.kind == __KIND_PIPE) {
    f->flags |= F_NOSEEK; /* tty, pipe or anything without a node */
  } else if (fflags & F_APPEND) {
    if (fflags & F_CANREAD)
      raw_seek(f, 0); /* "a+" reads start at the beginning */
    else
      f->off = st.size;
  } else {
    /* fdopen may receive a descriptor that is already past the start */
    int saved = errno;
    int64_t pos = __seek(fd, 0, SEEK_CUR);
    if (pos > 0)
      f->off = (uint64_t)pos;
    errno = saved;
  }
  list_add(f);
  return f;
}

FILE *fopen(const char *restrict filename, const char *restrict mode) {
  uint32_t oflags, fflags;
  if (parse_mode(mode, &oflags, &fflags) < 0) {
    errno = EINVAL;
    return NULL;
  }

  int64_t fd = __open_mode(filename, oflags, __masked(0666));
  if (fd < 0)
    return NULL;

  FILE *f = make_file((uint32_t)fd, fflags);
  if (!f) {
    int saved = errno;
    __close((uint32_t)fd);
    errno = saved;
    return NULL;
  }
  return f;
}

FILE *fdopen(int fd, const char *mode) {
  uint32_t oflags, fflags;
  if (fd < 0) {
    errno = EBADF;
    return NULL;
  }
  if (parse_mode(mode, &oflags, &fflags) < 0) {
    errno = EINVAL;
    return NULL;
  }
  return make_file((uint32_t)fd, fflags);
}

int fclose(FILE *f) {
  if (!f)
    return EOF;
  list_remove(f);
  flockfile(f);
  int r = (f->wpos && flush_write(f) == EOF) ? EOF : 0;
  if (close((int)f->fd) < 0)
    r = EOF;
  if (f->flags & F_OWNBUF)
    free(f->buf);
  funlockfile(f);
  if (!(f->flags & F_STATIC))
    free(f);
  return r;
}

size_t fwrite(const void *restrict ptr, size_t size, size_t nmemb,
              FILE *restrict f) {
  flockfile(f);
  size_t r = write_unlocked(ptr, size, nmemb, f);
  funlockfile(f);
  return r;
}

size_t fread(void *restrict ptr, size_t size, size_t nmemb, FILE *restrict f) {
  flockfile(f);
  size_t r = read_unlocked(ptr, size, nmemb, f);
  funlockfile(f);
  return r;
}

int fgetc(FILE *f) {
  flockfile(f);
  int r = getc_locked(f);
  funlockfile(f);
  return r;
}

int ungetc(int c, FILE *f) {
  flockfile(f);
  int r = unget_locked(c, f);
  funlockfile(f);
  return r;
}

int fseek(FILE *f, long offset, int whence) {
  flockfile(f);
  int r = seek_locked(f, offset, whence);
  funlockfile(f);
  return r;
}

long ftell(FILE *f) {
  flockfile(f);
  long r = tell_locked(f);
  funlockfile(f);
  return r;
}

int fgetpos(FILE *restrict f, fpos_t *restrict pos) {
  flockfile(f);
  int r = getpos_locked(f, pos);
  funlockfile(f);
  return r;
}

int setvbuf(FILE *restrict f, char *restrict buf, int mode, size_t size) {
  flockfile(f);
  int r = setvbuf_locked(f, buf, mode, size);
  funlockfile(f);
  return r;
}
