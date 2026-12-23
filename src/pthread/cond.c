#include <errno.h>
#include <limits.h>

#include "internal/lock.h"
#include "internal/pthread.h"

int pthread_condattr_init(pthread_condattr_t *attr) {
  attr->__clock = CLOCK_REALTIME;
  return 0;
}

int pthread_condattr_destroy(pthread_condattr_t *attr) {
  (void)attr;
  return 0;
}

int pthread_condattr_setclock(pthread_condattr_t *attr, clockid_t clock) {
  if (clock != CLOCK_REALTIME && clock != CLOCK_MONOTONIC)
    return EINVAL;
  attr->__clock = clock;
  return 0;
}

int pthread_condattr_getclock(const pthread_condattr_t *restrict attr,
                              clockid_t *restrict clock) {
  *clock = attr->__clock;
  return 0;
}

int pthread_cond_init(pthread_cond_t *restrict c,
                      const pthread_condattr_t *restrict attr) {
  *c = (pthread_cond_t){.__clock = attr ? attr->__clock : CLOCK_REALTIME};
  return 0;
}

int pthread_cond_destroy(pthread_cond_t *c) {
  (void)c;
  return 0;
}

/* A signal changes the sequence, so one sent after unlocking is not lost. */
int pthread_cond_timedwait(pthread_cond_t *restrict c,
                           pthread_mutex_t *restrict m,
                           const struct timespec *restrict deadline) {
  if (deadline && (deadline->tv_nsec < 0 || deadline->tv_nsec >= 1000000000L))
    return EINVAL;
  uint32_t seq = __atomic_load_n(&c->__seq, __ATOMIC_SEQ_CST);
  int err = pthread_mutex_unlock(m);
  if (err)
    return err;
  int waited = __timed_wait(&c->__seq, seq, c->__clock, deadline);
  err = pthread_mutex_lock(m);
  return err ? err : waited;
}

int pthread_cond_wait(pthread_cond_t *restrict c, pthread_mutex_t *restrict m) {
  return pthread_cond_timedwait(c, m, NULL);
}

int pthread_cond_signal(pthread_cond_t *c) {
  __atomic_add_fetch(&c->__seq, 1, __ATOMIC_SEQ_CST);
  __futex_wake(&c->__seq, 1);
  return 0;
}

int pthread_cond_broadcast(pthread_cond_t *c) {
  __atomic_add_fetch(&c->__seq, 1, __ATOMIC_SEQ_CST);
  __futex_wake(&c->__seq, INT_MAX);
  return 0;
}
