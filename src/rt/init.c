#include "stdio/stdio.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv, char **envp);
void __init_tls(const uint64_t *aux);

char **environ;
char *program_invocation_name = "";
char *program_invocation_short_name = "";

_Noreturn void __libc_start(uint64_t *sp) {
  int argc = (int)sp[0];
  char **argv = (char **)(sp + 1);
  environ = argv + argc + 1;

  char **p = environ;
  while (*p)
    p++;
  __init_tls((const uint64_t *)(p + 1));

  if (argc > 0 && argv[0]) {
    char *slash = strrchr(argv[0], '/');
    program_invocation_name = argv[0];
    program_invocation_short_name = slash ? slash + 1 : argv[0];
  }

  __init_stdio();

  int ret = main(argc, argv, environ);

  __exit_stdio();

  exit(ret);
}
