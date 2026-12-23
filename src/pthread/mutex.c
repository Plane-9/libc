#include <errno.h>
#include <limits.h>

#include "internal/lock.h"
#include "internal/pthread.h"

#define NS_PER_SEC 1000000000L

int __timed_wait(const uint32_t *addr, uint32_t value, clockid_t clock,
                 const struct timespec *deadline) {
  uint64_t timeout = __FUTEX_NO_TIMEOUT;
  if (deadline) {
    if (deadline->tv_nsec < 0 || deadline->tv_nsec >= NS_PER_SEC)
      return EINVAL;
    struct timespec now;
    int saved = errno;
    int failed = clock_gettime(clock, &now);
    errno = saved;
    if (failed)
      return EINVAL;
    time_t sec = deadline->tv_sec - now.tv_sec;
    long nsec = deadline->tv_nsec - now.tv_nsec;
    if (nsec < 0) {
      sec--;
      nsec += NS_PER_SEC;
    }
    if (sec < 0 || (sec == 0 && nsec == 0))
      return ETIMEDOUT;
    if (sec < (time_t)(INT64_MAX / NS_PER_SEC))
      timeout = (uint64_t)sec * NS_PER_SEC + (uint64_t)nsec;
  }
  return __futex_wait(addr, value, timeout) == -ETIMEDOUT ? ETIMEDOUT : 0;
}

int pthread_mutexattr_init(pthread_mutexattr_t *attr) {
  attr->__type = PTHREAD_MUTEX_DEFAULT;
  return 0;
}

int pthread_mutexattr_destroy(pthread_mutexattr_t *attr) {
  (void)attr;
  return 0;
}

int pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type) {
  if (type < PTHREAD_MUTEX_NORMAL || type > PTHREAD_MUTEX_ERRORCHECK)
    return EINVAL;
  attr->__type = type;
  return 0;
}

int pthread_mutexattr_gettype(const pthread_mutexattr_t *attr, int *type) {
  *type = attr->__type;
  return 0;
}

int pthread_mutex_init(pthread_mutex_t *restrict m,
                       const pthread_mutexattr_t *restrict attr) {
  *m = (pthread_mutex_t){.__type = attr ? attr->__type : PTHREAD_MUTEX_DEFAULT};
  return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *m) {
  return __atomic_load_n(&m->__lock, __ATOMIC_RELAXED) ? EBUSY : 0;
}

static int owned(pthread_mutex_t *m) {
  return __atomic_load_n(&m->__owner, __ATOMIC_RELAXED) == __self();
}

static void take(pthread_mutex_t *m) {
  __atomic_store_n(&m->__owner, __self(), __ATOMIC_RELAXED);
  m->__count = 1;
}

/* What locking a mutex this thread already holds gives, or -1 to wait. */
static int relock(pthread_mutex_t *m) {
  if (m->__type == PTHREAD_MUTEX_NORMAL || !owned(m))
    return -1;
  if (m->__type == PTHREAD_MUTEX_ERRORCHECK)
    return EDEADLK;
  if (m->__count == UINT_MAX)
    return EAGAIN;
  m->__count++;
  return 0;
}

int pthread_mutex_trylock(pthread_mutex_t *m) {
  int r = relock(m);
  if (r >= 0)
    return r == EDEADLK ? EBUSY : r;
  if (!__trylock(&m->__lock))
    return EBUSY;
  take(m);
  return 0;
}

int pthread_mutex_timedlock(pthread_mutex_t *restrict m,
                            const struct timespec *restrict deadline) {
  int r = relock(m);
  if (r >= 0)
    return r;
  if (!__trylock(&m->__lock)) {
    while (__atomic_exchange_n(&m->__lock, 2, __ATOMIC_ACQUIRE)) {
      int err = __timed_wait(&m->__lock, 2, CLOCK_REALTIME, deadline);
      if (err)
        return err;
    }
  }
  take(m);
  return 0;
}

int pthread_mutex_lock(pthread_mutex_t *m) {
  return pthread_mutex_timedlock(m, NULL);
}

int pthread_mutex_unlock(pthread_mutex_t *m) {
  if (m->__type != PTHREAD_MUTEX_NORMAL) {
    if (!owned(m))
      return EPERM;
    if (--m->__count)
      return 0;
  }
  __atomic_store_n(&m->__owner, NULL, __ATOMIC_RELAXED);
  __unlock(&m->__lock);
  return 0;
}
