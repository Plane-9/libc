#include "internal/lock.h"
#include "stdio/stdio.h"
#include "unistd/internal.h"
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

static void (*_atexit_funcs[32])(void);
static int _atexit_func_count = 0;
static __lock_t lock;

void __atexit_fork_lock(void) { __lock(&lock); }
void __atexit_fork_unlock(void) { __unlock(&lock); }

/* Unlocked while a handler runs, which may register more. */
static void (*pop_handler(void))(void) {
  __lock(&lock);
  void (*f)(void) =
      _atexit_func_count ? _atexit_funcs[--_atexit_func_count] : NULL;
  __unlock(&lock);
  return f;
}

_Noreturn void exit(int status) {
  void (*f)(void);
  while ((f = pop_handler()))
    f();
  __exit_stdio();
  _exit(status);
}

/* A handler may run, but abort does not return. */
_Noreturn void abort(void) {
  raise(SIGABRT);
  __die(SIGABRT);
}

int atexit(void (*func)(void)) {
  int r = -1;
  __lock(&lock);
  if (_atexit_func_count < 32) {
    _atexit_funcs[_atexit_func_count++] = func;
    r = 0;
  }
  __unlock(&lock);
  return r;
}
