#include <errno.h>
#include <limits.h>

#include "internal/lock.h"
#include "internal/pthread.h"

/* The state counts the readers. Readers come first, so writers can starve. */
#define WRITER UINT32_MAX

int pthread_rwlockattr_init(pthread_rwlockattr_t *attr) {
  attr->__unused = 0;
  return 0;
}

int pthread_rwlockattr_destroy(pthread_rwlockattr_t *attr) {
  (void)attr;
  return 0;
}

int pthread_rwlock_init(pthread_rwlock_t *restrict l,
                        const pthread_rwlockattr_t *restrict attr) {
  (void)attr;
  *l = (pthread_rwlock_t){0};
  return 0;
}

int pthread_rwlock_destroy(pthread_rwlock_t *l) {
  return __atomic_load_n(&l->__state, __ATOMIC_RELAXED) ? EBUSY : 0;
}

static int try_state(pthread_rwlock_t *l, int write) {
  uint32_t s = __atomic_load_n(&l->__state, __ATOMIC_SEQ_CST);
  while (write ? s == 0 : s < WRITER - 1) {
    if (__atomic_compare_exchange_n(&l->__state, &s, write ? WRITER : s + 1, 0,
                                    __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
      return 0;
  }
  return EBUSY;
}

static int lock(pthread_rwlock_t *l, int write,
                const struct timespec *deadline) {
  while (try_state(l, write)) {
    __atomic_add_fetch(&l->__waiters, 1, __ATOMIC_SEQ_CST);
    uint32_t s = __atomic_load_n(&l->__state, __ATOMIC_SEQ_CST);
    int err = 0;
    if (write ? s != 0 : s >= WRITER - 1)
      err = __timed_wait(&l->__state, s, CLOCK_REALTIME, deadline);
    __atomic_sub_fetch(&l->__waiters, 1, __ATOMIC_SEQ_CST);
    if (err)
      return err;
  }
  return 0;
}

int pthread_rwlock_rdlock(pthread_rwlock_t *l) { return lock(l, 0, NULL); }
int pthread_rwlock_wrlock(pthread_rwlock_t *l) { return lock(l, 1, NULL); }
int pthread_rwlock_tryrdlock(pthread_rwlock_t *l) { return try_state(l, 0); }
int pthread_rwlock_trywrlock(pthread_rwlock_t *l) { return try_state(l, 1); }

int pthread_rwlock_timedrdlock(pthread_rwlock_t *restrict l,
                               const struct timespec *restrict deadline) {
  return lock(l, 0, deadline);
}

int pthread_rwlock_timedwrlock(pthread_rwlock_t *restrict l,
                               const struct timespec *restrict deadline) {
  return lock(l, 1, deadline);
}

int pthread_rwlock_unlock(pthread_rwlock_t *l) {
  uint32_t s = __atomic_load_n(&l->__state, __ATOMIC_SEQ_CST);
  uint32_t next;
  do {
    if (!s)
      return EPERM;
    next = s == WRITER ? 0 : s - 1;
  } while (!__atomic_compare_exchange_n(&l->__state, &s, next, 0,
                                        __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST));
  if (!next && __atomic_load_n(&l->__waiters, __ATOMIC_SEQ_CST))
    __futex_wake(&l->__state, INT_MAX);
  return 0;
}
