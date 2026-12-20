#include "internal/syscall.h"
#include <errno.h>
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
};

struct FILE {
  uint32_t fd;
  uint32_t flags;
  int buffering_mode;

  uint8_t *buf;
  size_t buf_size;
  size_t rpos, rend; /* unread input: buf[rpos..rend) */
  size_t wpos;       /* pending output: buf[0..wpos)  */
  uint8_t unbuf[1];  /* backing store for _IONBF reads */

  FILE *prev, *next; /* list of open streams */
};

static FILE *open_files;

static void list_add(FILE *f) {
  f->prev = NULL;
  f->next = open_files;
  if (open_files)
    open_files->prev = f;
  open_files = f;
}

static void list_remove(FILE *f) {
  if (f->prev)
    f->prev->next = f->next;
  else
    open_files = f->next;
  if (f->next)
    f->next->prev = f->prev;
}

static FILE __stdin = {
    .fd = 0, .flags = F_CANREAD | F_STATIC, .buffering_mode = _IOFBF};
static FILE __stdout = {
    .fd = 1, .flags = F_CANWRITE | F_STATIC, .buffering_mode = _IOFBF};
static FILE __stderr = {
    .fd = 2, .flags = F_CANWRITE | F_STATIC, .buffering_mode = _IONBF};
FILE *stdin = &__stdin, *stdout = &__stdout, *stderr = &__stderr;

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
    int64_t n = __write(f->fd, f->buf + done, f->wpos - done, __CURRENT_OFFSET);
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

static int fill_read(FILE *f) {
  ensure_buf(f);
  if (f == stdin && __stdout.wpos)
    flush_write(&__stdout); /* prompt before input */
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
    return 0;
  }
}

size_t fwrite(const void *restrict ptr, size_t size, size_t nmemb,
              FILE *restrict f) {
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
  f->rpos = f->rend = 0; /* drop unread input */

  const uint8_t *p = ptr;
  size_t left = total;

  if (f->buffering_mode == _IONBF) {
    while (left) {
      int64_t n = __write(f->fd, p, left, __CURRENT_OFFSET);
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

int fgetc(FILE *f) {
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

size_t fread(void *restrict ptr, size_t size, size_t nmemb, FILE *restrict f) {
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

int fflush(FILE *f) {
  if (!f) { /* flush every open stream */
    int r = 0;
    for (FILE *s = open_files; s; s = s->next)
      if (s->wpos && flush_write(s) == EOF)
        r = EOF;
    return r;
  }
  if (f->wpos)
    return flush_write(f);
  f->rpos = f->rend =
      0; /* NOTE: this should also seek back by the unread amount */
  return 0;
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
    *fflags = F_CANWRITE;
    break;
  default:
    return -1;
  }
  if (strchr(mode, '+')) {
    *open_flags |= __OPEN_FLAG_READ | __OPEN_FLAG_WRITE;
    *fflags |= F_CANREAD | F_CANWRITE;
  }
  return 0;
}

FILE *fopen(const char *restrict filename, const char *restrict mode) {
  uint32_t oflags, fflags;
  if (parse_mode(mode, &oflags, &fflags) < 0) {
    errno = EINVAL;
    return NULL;
  }

  int64_t fd = __open(filename, oflags);
  if (fd < 0)
    return NULL;

  FILE *f = calloc(1, sizeof *f);
  if (!f) {
    __close((uint32_t)fd);
    return NULL;
  }
  f->fd = (uint32_t)fd;
  f->flags = fflags;
  f->buffering_mode = isatty((int)fd) ? _IOLBF : _IOFBF;
  list_add(f);
  return f;
}

int ungetc(int c, FILE *f) {
  if (c == EOF || !(f->flags & F_CANREAD))
    return EOF;
  if (f->wpos && flush_write(f) == EOF)
    return EOF;
  if (!f->buf)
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

FILE *freopen(const char *restrict filename, const char *restrict mode,
              FILE *restrict stream) {
  if (!stream)
    return fopen(filename, mode);
  fflush(stream);
  __close(stream->fd);
  uint32_t oflags, fflags;
  if (parse_mode(mode, &oflags, &fflags) < 0) {
    errno = EINVAL;
    return NULL;
  }
  int64_t fd = __open(filename, oflags);
  if (fd < 0)
    return NULL;
  stream->fd = (uint32_t)fd;
  stream->flags = fflags;
  stream->rpos = stream->rend = 0;
  return stream;
}

int fclose(FILE *f) {
  if (!f)
    return EOF;
  int r = (f->wpos && flush_write(f) == EOF) ? EOF : 0;
  if (__close(f->fd) < 0)
    r = EOF;
  list_remove(f);
  if (f->flags & F_OWNBUF)
    free(f->buf);
  if (!(f->flags & F_STATIC))
    free(f);
  return r;
}

void __init_stdio(void) {
  __stdout.buffering_mode = isatty(1) ? _IOLBF : _IOFBF;
  list_add(&__stdin);
  list_add(&__stdout);
  list_add(&__stderr);
}

void __exit_stdio(void) { fflush(NULL); }
