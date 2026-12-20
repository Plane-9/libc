#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "internal/syscall.h"

#define AUX_END 0
#define AUX_TLS 1
#define AUX_TLS_FILE_SIZE 2
#define AUX_TLS_SIZE 3
#define AUX_TLS_ALIGN 4

#define PROT_READ 1
#define PROT_WRITE 2

struct tcb {
  struct tcb *self;
};

static uint64_t align_up(uint64_t n, uint64_t align) {
  return (n + align - 1) & ~(align - 1);
}

void __init_tls(const uint64_t *aux) {
  uint64_t image = 0, file_size = 0, size = 0, align = 1;

  for (; aux[0] != AUX_END; aux += 2) {
    switch (aux[0]) {
    case AUX_TLS:
      image = aux[1];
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

  uint64_t offset = align_up(size, align);
  uint64_t tp_align =
      align > _Alignof(struct tcb) ? align : _Alignof(struct tcb);
  void *block = __mmap(offset + tp_align + sizeof(struct tcb),
                       __MMAP_PROT_READ | __MMAP_PROT_WRITE);
  if (block == (void *)-1)
    _exit(100 - (int)(size_t)block);

  uint64_t tp = align_up((uint64_t)block + offset, tp_align);

  /* mmap memory is zeroed, so only the initialised part is copied. */
  if (file_size)
    memcpy((void *)(tp - offset), (const void *)image, file_size);
  ((struct tcb *)tp)->self = (struct tcb *)tp;

  long ret = __tls((void *)tp);
  if (ret < 0)
    _exit(100 - (int)ret);
}
