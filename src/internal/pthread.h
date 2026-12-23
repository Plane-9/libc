#pragma once

#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <time.h>

enum { __THREAD_JOINABLE, __THREAD_DETACHED, __THREAD_EXITING };

/* The thread control block, at the thread pointer. */
struct __pthread {
  struct __pthread *self; /* must be first: x86-64 TLS reads it at %fs:0 */
  uint32_t alive;         /* cleared and woken when the thread is gone */
  int state;
  int is_main;
  void *map; /* stack and TLS; map_len is 0 for the main thread */
  size_t map_len;
  size_t stack_size;
  void *(*start)(void *);
  void *arg;
  void *result;
  sigset_t sigmask; /* only to hand the creator's mask to the thread */
  struct __ptcb *cleanup;
  struct {
    void *value;
    uint32_t generation;
  } tsd[PTHREAD_KEYS_MAX];
};

size_t __tls_block_size(void);
/* Lays out TLS in `block`, zeroed memory of that size. */
struct __pthread *__tls_setup(void *block);

/* Calls __pthread_entry(tcb) on a new thread; returns its id or -errno. */
long __thread_start(unsigned long flags, void *stack, struct __pthread *tcb);
_Noreturn void __pthread_entry(struct __pthread *tcb);

void __run_key_destructors(void);
void __pthread_fork_child(void);

sigset_t __get_sigmask(void);
void __set_sigmask(sigset_t mask);

/* Sleeps while *addr is `value`, until `deadline` on `clock` (NULL: forever).
 * Returns ETIMEDOUT, EINVAL or 0, which may be spurious. */
int __timed_wait(const uint32_t *addr, uint32_t value, clockid_t clock,
                 const struct timespec *deadline);
