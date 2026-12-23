#include <errno.h>
#include <limits.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>

#include "internal/lock.h"
#include "internal/pthread.h"

#define PAGE 4096
#define DEFAULT_STACK (256 * 1024)

/* Threads that have not exited, the main one included. */
static uint32_t thread_count = 1;

pthread_t pthread_self(void) { return __self(); }

int pthread_equal(pthread_t a, pthread_t b) { return a == b; }

int sched_yield(void) { return __yield() < 0 ? -1 : 0; }

int pthread_attr_init(pthread_attr_t *attr) {
  *attr = (pthread_attr_t){.__stack_size = DEFAULT_STACK,
                           .__guard_size = PAGE,
                           .__detach_state = PTHREAD_CREATE_JOINABLE};
  return 0;
}

int pthread_attr_destroy(pthread_attr_t *attr) {
  (void)attr;
  return 0;
}

int pthread_attr_setstacksize(pthread_attr_t *attr, size_t size) {
  if (size < PTHREAD_STACK_MIN)
    return EINVAL;
  attr->__stack_size = size;
  return 0;
}

int pthread_attr_getstacksize(const pthread_attr_t *attr, size_t *size) {
  *size = attr->__stack_size;
  return 0;
}

/* The kernel always leaves one unmapped page below a mapping. */
int pthread_attr_setguardsize(pthread_attr_t *attr, size_t size) {
  attr->__guard_size = size;
  return 0;
}

int pthread_attr_getguardsize(const pthread_attr_t *attr, size_t *size) {
  *size = attr->__guard_size;
  return 0;
}

int pthread_attr_setdetachstate(pthread_attr_t *attr, int state) {
  if (state != PTHREAD_CREATE_JOINABLE && state != PTHREAD_CREATE_DETACHED)
    return EINVAL;
  attr->__detach_state = state;
  return 0;
}

int pthread_attr_getdetachstate(const pthread_attr_t *attr, int *state) {
  *state = attr->__detach_state;
  return 0;
}

int pthread_create(pthread_t *restrict thread,
                   const pthread_attr_t *restrict attr, void *(*start)(void *),
                   void *restrict arg) {
  pthread_attr_t defaults;
  if (!attr) {
    pthread_attr_init(&defaults);
    attr = &defaults;
  }

  size_t stack = attr->__stack_size;
  size_t tls = __tls_block_size();
  if (stack > SIZE_MAX / 2)
    return EAGAIN;
  stack = (stack + 15) & ~(size_t)15;
  size_t len = (stack + tls + PAGE - 1) & ~(size_t)(PAGE - 1);

  int saved = errno;
  char *map = __mmap(len, __MMAP_PROT_READ | __MMAP_PROT_WRITE);
  if (map == (void *)-1) {
    errno = saved;
    return EAGAIN;
  }

  struct __pthread *t = __tls_setup(map + stack);
  t->alive = 1;
  t->state = attr->__detach_state == PTHREAD_CREATE_DETACHED
                 ? __THREAD_DETACHED
                 : __THREAD_JOINABLE;
  t->map = map;
  t->map_len = len;
  t->stack_size = stack;
  t->start = start;
  t->arg = arg;
  t->sigmask = __get_sigmask();

  __atomic_add_fetch(&thread_count, 1, __ATOMIC_SEQ_CST);
  /* Set before the thread runs, so that it and its signal handlers see it. */
  *thread = t;
  long id = __thread_start(__RFORK_FLAGS_RFPROC | __RFORK_FLAGS_RFMEM |
                               __RFORK_FLAGS_RFNOWAIT | __RFORK_FLAGS_RFTLS,
                           map + stack, t);
  if (id < 0) {
    __atomic_sub_fetch(&thread_count, 1, __ATOMIC_SEQ_CST);
    __munmap(map, len);
    errno = saved;
    return EAGAIN;
  }
  return 0;
}

_Noreturn void __pthread_entry(struct __pthread *t) {
  __set_sigmask(t->sigmask);
  pthread_exit(t->start(t->arg));
}

void __pthread_cleanup_push(struct __ptcb *cb, void (*f)(void *), void *arg) {
  cb->__f = f;
  cb->__arg = arg;
  cb->__next = __self()->cleanup;
  __self()->cleanup = cb;
}

void __pthread_cleanup_pop(struct __ptcb *cb, int execute) {
  __self()->cleanup = cb->__next;
  if (execute)
    cb->__f(cb->__arg);
}

_Noreturn void pthread_exit(void *result) {
  struct __pthread *t = __self();
  while (t->cleanup)
    __pthread_cleanup_pop(t->cleanup, 1);
  __run_key_destructors();
  t->result = result;

  if (t->is_main) {
    /* The process ends with its first task, so that one waits for the rest. */
    __atomic_store_n(&t->alive, 0, __ATOMIC_RELEASE);
    __futex_wake(&t->alive, INT_MAX);
    uint32_t n;
    while ((n = __atomic_load_n(&thread_count, __ATOMIC_SEQ_CST)) > 1)
      __futex_wait(&thread_count, n, __FUTEX_NO_TIMEOUT);
    exit(0);
  }

  __atomic_sub_fetch(&thread_count, 1, __ATOMIC_SEQ_CST);
  __futex_wake(&thread_count, INT_MAX);

  /* Either way the kernel finishes once the stack is no longer in use. */
  int expected = __THREAD_JOINABLE;
  if (__atomic_compare_exchange_n(&t->state, &expected, __THREAD_EXITING, 0,
                                  __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
    __syscall(SYS_EXIT, 0, __EXIT_FLAGS_THREAD | __EXIT_FLAGS_CLEAR,
              (sysarg_t)(uintptr_t)&t->alive, 0, 0, 0);
  else
    __syscall(SYS_EXIT, 0, __EXIT_FLAGS_THREAD | __EXIT_FLAGS_UNMAP, 0,
              (sysarg_t)(uintptr_t)t->map, t->map_len, 0);
  __builtin_unreachable();
}

static void reclaim(struct __pthread *t, void **result) {
  uint32_t alive;
  while ((alive = __atomic_load_n(&t->alive, __ATOMIC_ACQUIRE)))
    __futex_wait(&t->alive, alive, __FUTEX_NO_TIMEOUT);
  if (result)
    *result = t->result;
  if (t->map_len) {
    int saved = errno;
    __munmap(t->map, t->map_len);
    errno = saved;
  }
}

int pthread_join(pthread_t t, void **result) {
  if (t == __self())
    return EDEADLK;
  if (__atomic_load_n(&t->state, __ATOMIC_SEQ_CST) == __THREAD_DETACHED)
    return EINVAL;
  reclaim(t, result);
  return 0;
}

int pthread_detach(pthread_t t) {
  int expected = __THREAD_JOINABLE;
  if (__atomic_compare_exchange_n(&t->state, &expected, __THREAD_DETACHED, 0,
                                  __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
    return 0;
  if (expected != __THREAD_EXITING)
    return EINVAL;
  reclaim(t, NULL); /* it will not free itself any more */
  return 0;
}

int pthread_sigmask(int how, const sigset_t *restrict set,
                    sigset_t *restrict old) {
  int saved = errno;
  int err = sigprocmask(how, set, old) < 0 ? errno : 0;
  errno = saved;
  return err;
}

/* Notes go to a process, so another thread cannot be targeted. */
int pthread_kill(pthread_t t, int sig) {
  if (sig < 0 || sig >= NSIG)
    return EINVAL;
  if (sig == 0)
    return 0;
  if (t != __self())
    return ENOSYS;
  int saved = errno;
  int err = raise(sig) < 0 ? errno : 0;
  errno = saved;
  return err;
}

/* In the child of fork() only the calling thread exists. */
void __pthread_fork_child(void) {
  struct __pthread *t = __self();
  t->is_main = 1;
  t->state = __THREAD_JOINABLE;
  t->map_len = 0;
  thread_count = 1;
}
