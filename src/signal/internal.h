#pragma once

#include <stdint.h>

/* The start of the state the kernel saves for a handler. */
struct __saved {
  uint64_t r15, r14, r13, r12, rbp, rbx, r11, r10, r9, r8, rdi, rsi, rdx, rcx,
      rax, rip, cs, rflags, rsp, ss;
};

/* Sleeps until *flag is not 0 or for `ms`. A note between looking at the flag
 * and sleeping is not missed. */
long __sleep_unless(uint64_t ms, const int *flag);
extern const char __sleep_unless_end[];
