#include "internal/syscall.h"
#include <unistd.h>

_Noreturn void _exit(int status) {
  __exit(status & 0xff, 0);
  for (;;)
    ;
}
