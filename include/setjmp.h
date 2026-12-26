#pragma once

#include <signal.h>

typedef struct {
  unsigned long regs[8]; /* rbx, rbp, r12 to r15, rsp and rip */
  int has_mask;
  sigset_t mask;
} jmp_buf[1];
typedef jmp_buf sigjmp_buf;

/* Does not save the signal mask. */
int setjmp(jmp_buf env) __attribute__((__returns_twice__));
/* May also leave a signal handler. */
_Noreturn void longjmp(jmp_buf env, int val);
/* Saves the signal mask if `savemask` is not 0. */
int sigsetjmp(sigjmp_buf env, int savemask) __attribute__((__returns_twice__));
_Noreturn void siglongjmp(sigjmp_buf env, int val);

/* POSIX has these as macros too. */
#define setjmp(env) setjmp(env)
#define sigsetjmp(env, savemask) sigsetjmp(env, savemask)
