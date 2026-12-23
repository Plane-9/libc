#pragma once

#include <stdint.h>

#include "raw.h"
#include "syscall.h"

/* A futex mutex: 0 free, 1 locked, 2 locked with possible sleepers. */
typedef uint32_t __lock_t;

struct __pthread;

typedef struct {
  __lock_t lock;
  uint32_t count;
  struct __pthread *owner;
} __rlock_t;

/* These leave errno alone and return 0 or a negative errno. */
static inline long __futex_wait(const uint32_t *addr, uint32_t value,
                                uint64_t timeout_ns) {
  return (long)__syscall(SYS_FUTEX, (sysarg_t)(uintptr_t)addr, __FUTEX_OPS_WAIT,
                         value, timeout_ns, 0, 0);
}

static inline void __futex_wake(const uint32_t *addr, uint32_t count) {
  __syscall(SYS_FUTEX, (sysarg_t)(uintptr_t)addr, __FUTEX_OPS_WAKE, count, 0, 0,
            0);
}

static inline int __trylock(__lock_t *l) {
  uint32_t free = 0;
  return __atomic_compare_exchange_n(l, &free, 1, 0, __ATOMIC_ACQUIRE,
                                     __ATOMIC_RELAXED);
}

static inline void __lock(__lock_t *l) {
  if (!__trylock(l))
    while (__atomic_exchange_n(l, 2, __ATOMIC_ACQUIRE))
      __futex_wait(l, 2, __FUTEX_NO_TIMEOUT);
}

static inline void __unlock(__lock_t *l) {
  if (__atomic_exchange_n(l, 0, __ATOMIC_RELEASE) == 2)
    __futex_wake(l, 1);
}

static inline struct __pthread *__self(void) {
  return (struct __pthread *)__builtin_thread_pointer();
}

static inline void __rlock(__rlock_t *l) {
  struct __pthread *me = __self();
  if (__atomic_load_n(&l->owner, __ATOMIC_RELAXED) != me) {
    __lock(&l->lock);
    __atomic_store_n(&l->owner, me, __ATOMIC_RELAXED);
  }
  l->count++;
}

static inline int __rtrylock(__rlock_t *l) {
  struct __pthread *me = __self();
  if (__atomic_load_n(&l->owner, __ATOMIC_RELAXED) != me) {
    if (!__trylock(&l->lock))
      return 0;
    __atomic_store_n(&l->owner, me, __ATOMIC_RELAXED);
  }
  l->count++;
  return 1;
}

static inline void __runlock(__rlock_t *l) {
  if (--l->count == 0) {
    __atomic_store_n(&l->owner, NULL, __ATOMIC_RELAXED);
    __unlock(&l->lock);
  }
}

/* fork() holds these locks, so the child's copy of the memory is consistent. */
void __env_fork_lock(void), __env_fork_unlock(void);
void __atexit_fork_lock(void), __atexit_fork_unlock(void);
void __stdio_fork_lock(void), __stdio_fork_unlock(int child);
void __malloc_fork_lock(void), __malloc_fork_unlock(void);
