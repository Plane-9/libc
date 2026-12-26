#include "syscall.h"
#include "raw.h"
#include <errno.h>
#include <stdint.h>

#define ARG(x) ((sysarg_t)(x))
#define PTR(p) ((sysarg_t)(uintptr_t)(p))
#define RET(x) ((int64_t)(x))
#define FAIL(e) RET(__syscall_ret((sysarg_t) - (int64_t)(e)))

static size_t cstrlen(const char *s) {
  const char *p = s;
  while (*p)
    p++;
  return (size_t)(p - s);
}

#define STR(s) PTR(s), ARG(cstrlen(s))

_Noreturn void __exit(int32_t code, uint32_t flags) {
  __sys_exit(ARG(code), ARG(flags));
  for (;;) {
  }
}

_Noreturn void __exit_note(const char *note, size_t len) {
  __sys_exit_note(PTR(note), ARG(len));
  __exit(1, 0); /* the kernel refused the note */
}

int64_t __write(uint32_t fd, const void *buf, size_t len, uint64_t offset) {
  return RET(__sys_write(ARG(fd), PTR(buf), ARG(len), ARG(offset)));
}

int64_t __read(uint32_t fd, void *buf, size_t len, uint64_t offset) {
  return RET(__sys_read(ARG(fd), PTR(buf), ARG(len), ARG(offset)));
}

int64_t __open(const char *path, uint32_t flags) {
  return RET(__sys_open(STR(path), ARG(flags), 0));
}

int64_t __open_mode(const char *path, uint32_t flags, uint32_t mode) {
  return RET(__sys_open(STR(path), ARG(flags | __OPEN_FLAG_MODE), ARG(mode)));
}

int64_t __close(uint32_t fd) { return RET(__sys_close(ARG(fd))); }

int64_t __seek(uint32_t fd, int64_t offset, int whence) {
  return RET(__sys_seek(ARG(fd), ARG(offset), ARG(whence)));
}

void *__brk(void *addr) { return (void *)__sys_brk(PTR(addr)); }

int64_t __exec(const char *path, const char *args, size_t args_len,
               const char *env, size_t env_len) {
  return RET(
      __sys_exec(STR(path), PTR(args), ARG(args_len), PTR(env), ARG(env_len)));
}

size_t __argv_pack(const char *const *argv, char *buf, size_t cap) {
  size_t len = 0;
  for (; argv && *argv; argv++) {
    size_t n = cstrlen(*argv) + 1;
    if (len <= cap && n <= cap - len) {
      for (size_t i = 0; i < n; i++)
        buf[len + i] = (*argv)[i];
    }
    len += n;
  }
  return len;
}

int64_t __create(const char *path, const char *args, size_t args_len) {
  return RET(__sys_create(STR(path), PTR(args), ARG(args_len)));
}

static int64_t create_packed(const char *path, const char *p0, const char *p1,
                             const char *p2) {
  char buf[2 * __PATH_MAX + 32];
  const char *parts[3] = {p0, p1, p2};
  size_t len = 0;

  for (int i = 0; i < 3 && parts[i]; i++) {
    size_t n = cstrlen(parts[i]) + 1;
    if (n > sizeof buf - len)
      return FAIL(ENAMETOOLONG);
    for (size_t j = 0; j < n; j++)
      buf[len + j] = parts[i][j];
    len += n;
  }
  return __create(path, buf, len);
}

int64_t __create_file(const char *path, int has_size, uint64_t size) {
  if (!has_size)
    return create_packed(path, "file", NULL, NULL);

  char num[21];
  size_t i = sizeof num;
  num[--i] = '\0';
  do {
    num[--i] = (char)('0' + size % 10);
    size /= 10;
  } while (size);
  return create_packed(path, "file", &num[i], NULL);
}

int64_t __create_dir(const char *path, uint32_t mode) {
  char octal[] = {(char)('0' + (mode >> 6 & 7)), (char)('0' + (mode >> 3 & 7)),
                  (char)('0' + (mode & 7)), '\0'};
  return create_packed(path, "dir", octal, NULL);
}

int64_t __create_symlink(const char *path, const char *target) {
  return create_packed(path, "sym", target, NULL);
}

int64_t __create_attachment(const char *path, const char *provider,
                            const char *args) {
  return create_packed(path, "att", provider, (args && *args) ? args : NULL);
}

int64_t __remove(const char *path) { return RET(__sys_remove(STR(path))); }

int64_t __readsym(const char *path, char buf[__PATH_MAX]) {
  return RET(__sys_readsym(STR(path), PTR(buf)));
}

int64_t __pipe(uint32_t fds[2], uint32_t flags) {
  return RET(__sys_pipe(PTR(fds), ARG(flags)));
}

int64_t __fdflags(uint32_t fd, uint64_t flags) {
  return RET(__sys_fdflags(ARG(fd), ARG(flags)));
}

int64_t __stat(const char *path, __stat_t *st) {
  st->struct_size = sizeof *st;
  return RET(__sys_stat(STR(path), PTR(st)));
}

int64_t __fstat(uint32_t fd, __stat_t *st) {
  st->struct_size = sizeof *st;
  return RET(__sys_fstat(ARG(fd), PTR(st)));
}

int64_t __rename(const char *old_path, const char *new_path) {
  return RET(__sys_rename(STR(old_path), STR(new_path)));
}

int64_t __yield(void) { return RET(__sys_yield()); }

int64_t __sleep(uint64_t ms) { return RET(__sys_sleep(ARG(ms))); }

int64_t __deffsp(const char *name) { return RET(__sys_deffsp(STR(name))); }

int64_t __fsync(uint32_t fd) { return RET(__sys_fsync(ARG(fd))); }

void *__mmap(size_t len, uint32_t prot) {
  return (void *)__sys_mmap(ARG(len), ARG(prot));
}

int64_t __munmap(void *addr, size_t len) {
  return RET(__sys_munmap(PTR(addr), ARG(len)));
}

int64_t __rfork(uint32_t flags, void *stack) {
  return RET(__sys_rfork(ARG(flags), PTR(stack)));
}

int64_t __setstat(const char *path, const __stat_changes_t *changes) {
  return RET(__sys_setstat(STR(path), PTR(changes)));
}

int64_t __fsetstat(uint32_t fd, const __stat_changes_t *changes) {
  return RET(__sys_fsetstat(ARG(fd), PTR(changes)));
}

int64_t __futex(const volatile uint32_t *addr, uint32_t op, uint32_t value,
                uint64_t timeout_ns) {
  return RET(__sys_futex(PTR(addr), ARG(op), ARG(value), ARG(timeout_ns)));
}

int64_t __notify(void (*handler)(void)) {
  return RET(__sys_notify(PTR(handler)));
}

int64_t __noted(const void *saved) { return RET(__sys_noted(PTR(saved))); }

int64_t __noteact(const char *note, uint64_t action) {
  return RET(__sys_noteact(STR(note), ARG(action)));
}

int64_t __tls(void *addr) { return RET(__sys_tls(PTR(addr))); }

int64_t __clock(uint32_t id) { return RET(__sys_clock(ARG(id))); }

int64_t __poll(void *fds, size_t nfds, uint64_t timeout_ms) {
  return RET(__sys_poll(PTR(fds), ARG(nfds), ARG(timeout_ms)));
}
