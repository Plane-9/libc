#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "internal/pthread.h"
#include "internal/syscall.h"

#define AUX_END 0
#define AUX_TLS 1
#define AUX_TLS_FILE_SIZE 2
#define AUX_TLS_SIZE 3
#define AUX_TLS_ALIGN 4

/* The PT_TLS template, and where it goes relative to the thread pointer. */
static const void *image;
static uint64_t file_size, offset, tp_align;

static uint64_t align_up(uint64_t n, uint64_t align) {
  return (n + align - 1) & ~(align - 1);
}

size_t __tls_block_size(void) {
  return offset + tp_align + sizeof(struct __pthread);
}

struct __pthread *__tls_setup(void *block) {
  uint64_t tp = align_up((uint64_t)block + offset, tp_align);
  /* The block is zeroed, so only the initialised part is copied. */
  if (file_size)
    memcpy((void *)(tp - offset), image, file_size);
  struct __pthread *t = (struct __pthread *)tp;
  t->self = t;
  return t;
}

void __init_tls(const uint64_t *aux) {
  uint64_t size = 0, align = 1;

  for (; aux[0] != AUX_END; aux += 2) {
    switch (aux[0]) {
    case AUX_TLS:
      image = (const void *)aux[1];
      break;
    case AUX_TLS_FILE_SIZE:
      file_size = aux[1];
      break;
    case AUX_TLS_SIZE:
      size = aux[1];
      break;
    case AUX_TLS_ALIGN:
      align = aux[1] ? aux[1] : 1;
      break;
    }
  }

  offset = align_up(size, align);
  tp_align =
      align > _Alignof(struct __pthread) ? align : _Alignof(struct __pthread);
  void *block =
      __mmap(__tls_block_size(), __MMAP_PROT_READ | __MMAP_PROT_WRITE);
  if (block == (void *)-1)
    _exit(100 - (int)(size_t)block);

  struct __pthread *t = __tls_setup(block);
  t->alive = 1;
  t->is_main = 1;

  long ret = __tls(t);
  if (ret < 0)
    _exit(100 - (int)ret);
}
