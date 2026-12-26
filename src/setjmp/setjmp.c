#include "signal/internal.h"
#include <setjmp.h>
#include <stddef.h>

#define RSP 6

_Noreturn void __jump(jmp_buf env, int val);

int __save_mask(sigjmp_buf env, int savemask) {
  env->has_mask = savemask != 0;
  if (savemask)
    sigprocmask(SIG_BLOCK, NULL, &env->mask);
  return 0;
}

/* Runs on the stack of `env`, so a signal unblocked here interrupts the right
 * code. */
static _Noreturn void finish(jmp_buf env, int val) {
  if (env->has_mask)
    sigprocmask(SIG_SETMASK, &env->mask, NULL);
  __jump(env, val);
}

_Noreturn void longjmp(jmp_buf env, int val) {
  if (!val)
    val = 1;
  __leave_handler(env->regs[RSP], finish, env, val);
  finish(env, val);
}

_Noreturn void siglongjmp(sigjmp_buf env, int val) { longjmp(env, val); }
