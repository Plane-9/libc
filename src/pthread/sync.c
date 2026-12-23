#include <errno.h>
#include <limits.h>

#include "internal/lock.h"
#include "internal/pthread.h"

/* ---------- once ---------- */

enum { ONCE_NEW, ONCE_RUNNING, ONCE_DONE };

int pthread_once(pthread_once_t *once, void (*init)(void)) {
  uint32_t s;
  while ((s = __atomic_load_n(once, __ATOMIC_ACQUIRE)) != ONCE_DONE) {
    if (s == ONCE_NEW &&
        __atomic_compare_exchange_n(once, &s, ONCE_RUNNING, 0, __ATOMIC_ACQUIRE,
                                    __ATOMIC_ACQUIRE)) {
      init();
      __atomic_store_n(once, ONCE_DONE, __ATOMIC_RELEASE);
      __futex_wake(once, INT_MAX);
      break;
    }
    __futex_wait(once, ONCE_RUNNING, __FUTEX_NO_TIMEOUT);
  }
  return 0;
}

/* ---------- thread-specific data ---------- */

/* The generation tells a value of a deleted key from one of its successor. */
static struct {
  int used;
  uint32_t generation;
  void (*destructor)(void *);
} keys[PTHREAD_KEYS_MAX];
static __lock_t keys_lock;

int pthread_key_create(pthread_key_t *key, void (*destructor)(void *)) {
  int err = EAGAIN;
  __lock(&keys_lock);
  for (unsigned i = 0; i < PTHREAD_KEYS_MAX; i++) {
    if (keys[i].used)
      continue;
    keys[i].used = 1;
    keys[i].generation++;
    keys[i].destructor = destructor;
    *key = i;
    err = 0;
    break;
  }
  __unlock(&keys_lock);
  return err;
}

int pthread_key_delete(pthread_key_t key) {
  int err = EINVAL;
  __lock(&keys_lock);
  if (key < PTHREAD_KEYS_MAX && keys[key].used) {
    keys[key].used = 0;
    err = 0;
  }
  __unlock(&keys_lock);
  return err;
}

void *pthread_getspecific(pthread_key_t key) {
  if (key >= PTHREAD_KEYS_MAX || !keys[key].used ||
      __self()->tsd[key].generation != keys[key].generation)
    return NULL;
  return __self()->tsd[key].value;
}

int pthread_setspecific(pthread_key_t key, const void *value) {
  if (key >= PTHREAD_KEYS_MAX || !keys[key].used)
    return EINVAL;
  __self()->tsd[key].value = (void *)value;
  __self()->tsd[key].generation = keys[key].generation;
  return 0;
}

void __run_key_destructors(void) {
  for (int round = 0; round < PTHREAD_DESTRUCTOR_ITERATIONS; round++) {
    int ran = 0;
    for (unsigned i = 0; i < PTHREAD_KEYS_MAX; i++) {
      void *value = pthread_getspecific(i);
      void (*destructor)(void *) = keys[i].destructor;
      if (!value || !destructor)
        continue;
      __self()->tsd[i].value = NULL;
      destructor(value);
      ran = 1;
    }
    if (!ran)
      break;
  }
}

/* ---------- spin locks ---------- */

int pthread_spin_init(pthread_spinlock_t *l, int shared) {
  (void)shared;
  *l = 0;
  return 0;
}

int pthread_spin_destroy(pthread_spinlock_t *l) {
  (void)l;
  return 0;
}

int pthread_spin_trylock(pthread_spinlock_t *l) {
  return __atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE) ? EBUSY : 0;
}

/* There is one CPU, so the holder only runs if the spinner yields. */
int pthread_spin_lock(pthread_spinlock_t *l) {
  while (pthread_spin_trylock(l))
    __yield();
  return 0;
}

int pthread_spin_unlock(pthread_spinlock_t *l) {
  __atomic_store_n(l, 0, __ATOMIC_RELEASE);
  return 0;
}

/* ---------- barriers ---------- */

int pthread_barrier_init(pthread_barrier_t *restrict b,
                         const pthread_barrierattr_t *restrict attr,
                         unsigned count) {
  (void)attr;
  if (!count)
    return EINVAL;
  *b = (pthread_barrier_t){.__count = count};
  return 0;
}

int pthread_barrier_destroy(pthread_barrier_t *b) {
  return b->__waiting ? EBUSY : 0;
}

int pthread_barrier_wait(pthread_barrier_t *b) {
  __lock(&b->__lock);
  uint32_t round = b->__round;
  if (++b->__waiting == b->__count) {
    b->__waiting = 0;
    __atomic_store_n(&b->__round, round + 1, __ATOMIC_RELEASE);
    __unlock(&b->__lock);
    __futex_wake(&b->__round, INT_MAX);
    return PTHREAD_BARRIER_SERIAL_THREAD;
  }
  __unlock(&b->__lock);
  while (__atomic_load_n(&b->__round, __ATOMIC_ACQUIRE) == round)
    __futex_wait(&b->__round, round, __FUTEX_NO_TIMEOUT);
  return 0;
}
