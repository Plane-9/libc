#include "internal/lock.h"
#include "internal/syscall.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

#define ALIGN 16
#define PAGE 4096
#define GROW_MIN (64 * 1024)

typedef struct block {
  size_t size;
  struct block *next;
} block_t;

#define HDR sizeof(block_t)
_Static_assert(sizeof(block_t) % ALIGN == 0,
               "header must keep payload aligned");

static block_t *free_list = NULL;
static __lock_t lock;

void __malloc_fork_lock(void) { __lock(&lock); }
void __malloc_fork_unlock(void) { __unlock(&lock); }

static size_t align_up(size_t n, size_t a) { return (n + a - 1) & ~(a - 1); }

static void *heap_extend(size_t n) {
  char *cur = __brk(NULL);
  if (cur == (void *)-1)
    return NULL;
  cur = (char *)align_up((size_t)cur, ALIGN);
  char *want = cur + n;
  if (want < cur)
    return NULL;
  char *got = __brk(want);
  if (got == (void *)-1 || got < want)
    return NULL;
  return cur;
}

static void insert_free(block_t *b) {
  block_t *prev = NULL, *cur = free_list;
  while (cur && cur < b) {
    prev = cur;
    cur = cur->next;
  }
  b->next = cur;
  if (prev)
    prev->next = b;
  else
    free_list = b;

  if (cur && (char *)b + HDR + b->size == (char *)cur) {
    b->size += HDR + cur->size;
    b->next = cur->next;
  }
  if (prev && (char *)prev + HDR + prev->size == (char *)b) {
    prev->size += HDR + b->size;
    prev->next = b->next;
  }
}

static int grow(size_t need) {
  size_t total = need + HDR;
  if (total < need) /* overflow */
    return -1;
  if (total < GROW_MIN)
    total = GROW_MIN;
  total = align_up(total, PAGE);

  block_t *b = heap_extend(total);
  if (!b)
    return -1;
  b->size = total - HDR;
  insert_free(b);
  return 0;
}

/* The lock is held. */
static void *allocate(size_t size) {
  if (size == 0)
    size = 1;
  if (size > SIZE_MAX / 2) {
    errno = ENOMEM;
    return NULL;
  }
  size = align_up(size, ALIGN);

  for (int attempt = 0; attempt < 2; attempt++) {
    block_t *prev = NULL;
    for (block_t *b = free_list; b; prev = b, b = b->next) {
      if (b->size < size)
        continue;

      if (b->size >= size + HDR + ALIGN) {
        block_t *rest = (block_t *)((char *)(b + 1) + size);
        rest->size = b->size - size - HDR;
        rest->next = b->next;
        b->size = size;
        if (prev)
          prev->next = rest;
        else
          free_list = rest;
      } else {
        if (prev)
          prev->next = b->next;
        else
          free_list = b->next;
      }
      b->next = NULL;
      return b + 1;
    }
    if (grow(size) < 0)
      break;
  }
  errno = ENOMEM;
  return NULL;
}

void *malloc(size_t size) {
  __lock(&lock);
  void *p = allocate(size);
  __unlock(&lock);
  return p;
}

void free(void *ptr) {
  if (!ptr)
    return;
  __lock(&lock);
  insert_free((block_t *)ptr - 1);
  __unlock(&lock);
}

/* Over-allocates, then frees what precedes the first aligned address. */
static void *allocate_aligned(size_t align, size_t size) {
  if (align <= ALIGN)
    return malloc(size);
  if (align > SIZE_MAX / 4 || size > SIZE_MAX / 4) {
    errno = ENOMEM;
    return NULL;
  }
  size = align_up(size ? size : 1, ALIGN);

  __lock(&lock);
  char *p = allocate(size + align + HDR + ALIGN);
  if (p && (uintptr_t)p % align) {
    char *aligned = (char *)align_up((size_t)p + HDR + ALIGN, align);
    block_t *head = (block_t *)p - 1;
    block_t *b = (block_t *)aligned - 1;
    b->size = head->size - (size_t)(aligned - p);
    b->next = NULL;
    head->size = (size_t)((char *)b - p);
    insert_free(head);
    p = aligned;
  }
  __unlock(&lock);
  return p;
}

static int power_of_two(size_t n) { return n && !(n & (n - 1)); }

void *aligned_alloc(size_t align, size_t size) {
  if (!power_of_two(align)) {
    errno = EINVAL;
    return NULL;
  }
  return allocate_aligned(align, size);
}

int posix_memalign(void **out, size_t align, size_t size) {
  if (!power_of_two(align) || align % sizeof(void *))
    return EINVAL;
  int saved = errno;
  void *p = allocate_aligned(align, size);
  errno = saved;
  if (!p)
    return ENOMEM;
  *out = p;
  return 0;
}

void *calloc(size_t num, size_t size) {
  if (size != 0 && num > SIZE_MAX / size) {
    errno = ENOMEM;
    return NULL;
  }
  size_t total = num * size;
  void *p = malloc(total);
  if (!p)
    return NULL;

  unsigned char *c = p;
  for (size_t i = 0; i < total; i++)
    c[i] = 0;
  return p;
}

void *realloc(void *ptr, size_t new_size) {
  if (!ptr)
    return malloc(new_size);
  if (new_size == 0) {
    free(ptr);
    return NULL;
  }

  block_t *b = (block_t *)ptr - 1;
  if (new_size <= b->size)
    return ptr;

  void *np = malloc(new_size);
  if (!np)
    return NULL;

  unsigned char *src = ptr, *dst = np;
  for (size_t i = 0; i < b->size; i++)
    dst[i] = src[i];
  free(ptr);
  return np;
}
