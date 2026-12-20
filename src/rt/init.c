#include <stdint.h>
#include <stdlib.h>

#include "internal/syscall.h"
#include "stdio/stdio.h"

int main(int argc, char **argv, char **envp);
void __init_tls(const uint64_t *aux);

char **environ;

_Noreturn void __libc_start(uint64_t *sp) {
  int argc = (int)sp[0];
  char **argv = (char **)(sp + 1);
  environ = argv + argc + 1;

  char **p = environ;
  while (*p)
    p++;
  __init_tls((const uint64_t *)(p + 1));

  __init_stdio();

  int ret = main(argc, argv, environ);

  __exit_stdio();

  exit(ret);
}

_Noreturn void _exit(int status) {
  __exit(status, 0);
  for (;;)
    ;
}

_Noreturn void exit(int status) { _exit(status); }
