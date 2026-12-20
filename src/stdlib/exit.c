#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

static void (*_atexit_funcs[32])(void);
static int _atexit_func_count = 0;

_Noreturn void exit(int status) {
  for (int i = _atexit_func_count - 1; i >= 0; i--)
    _atexit_funcs[i]();
  _exit(status);
}

/* A handler may run, but abort does not return. */
_Noreturn void abort(void) {
  raise(SIGABRT);
  _exit(128 + SIGABRT);
}

int atexit(void (*func)(void)) {
  if (_atexit_func_count < 32) {
    _atexit_funcs[_atexit_func_count++] = func;
    return 0;
  }
  return -1;
}
