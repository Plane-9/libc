#include "raw.h"
#include "syscall.h"

sysarg_t __sys_exit(sysarg_t code, sysarg_t flags) {
  return __syscall_ret(__syscall(SYS_EXIT, code, flags, 0, 0, 0, 0));
}

sysarg_t __sys_exit_note(sysarg_t note_ptr, sysarg_t note_len) {
  return __syscall_ret(
      __syscall(SYS_EXIT, 0, __EXIT_FLAGS_NOTE, 0, note_ptr, note_len, 0));
}

sysarg_t __sys_write(sysarg_t fd, sysarg_t buf, sysarg_t buf_len,
                     sysarg_t offset) {
  return __syscall_ret(__syscall(SYS_WRITE, fd, buf, buf_len, offset, 0, 0));
}

sysarg_t __sys_read(sysarg_t fd, sysarg_t buf, sysarg_t buf_len,
                    sysarg_t offset) {
  return __syscall_ret(__syscall(SYS_READ, fd, buf, buf_len, offset, 0, 0));
}

sysarg_t __sys_open(sysarg_t path_ptr, sysarg_t path_len, sysarg_t flags,
                    sysarg_t mode) {
  return __syscall_ret(
      __syscall(SYS_OPEN, path_ptr, path_len, flags, mode, 0, 0));
}

sysarg_t __sys_close(sysarg_t fd) {
  return __syscall_ret(__syscall(SYS_CLOSE, fd, 0, 0, 0, 0, 0));
}

sysarg_t __sys_seek(sysarg_t fd, sysarg_t offset, sysarg_t whence) {
  return __syscall_ret(__syscall(SYS_SEEK, fd, offset, whence, 0, 0, 0));
}

sysarg_t __sys_brk(sysarg_t addr) {
  return __syscall_ret(__syscall(SYS_BRK, addr, 0, 0, 0, 0, 0));
}

sysarg_t __sys_spawn(sysarg_t args_ptr) {
  return __syscall_ret(__syscall(SYS_SPAWN, args_ptr, 0, 0, 0, 0, 0));
}

sysarg_t __sys_create(sysarg_t path_ptr, sysarg_t path_len, sysarg_t args_ptr,
                      sysarg_t args_len) {
  return __syscall_ret(
      __syscall(SYS_CREATE, path_ptr, path_len, args_ptr, args_len, 0, 0));
}

sysarg_t __sys_remove(sysarg_t path_ptr, sysarg_t path_len) {
  return __syscall_ret(__syscall(SYS_REMOVE, path_ptr, path_len, 0, 0, 0, 0));
}

sysarg_t __sys_readsym(sysarg_t path_ptr, sysarg_t path_len, sysarg_t buf_ptr) {
  return __syscall_ret(
      __syscall(SYS_READSYM, path_ptr, path_len, buf_ptr, 0, 0, 0));
}

sysarg_t __sys_pipe(sysarg_t fds_ptr, sysarg_t flags) {
  return __syscall_ret(__syscall(SYS_PIPE, fds_ptr, flags, 0, 0, 0, 0));
}

sysarg_t __sys_fdflags(sysarg_t fd, sysarg_t flags) {
  return __syscall_ret(__syscall(SYS_FDFLAGS, fd, flags, 0, 0, 0, 0));
}

sysarg_t __sys_stat(sysarg_t path_ptr, sysarg_t path_len, sysarg_t stat_ptr) {
  return __syscall_ret(
      __syscall(SYS_STAT, path_ptr, path_len, stat_ptr, 0, 0, 0));
}

sysarg_t __sys_fstat(sysarg_t fd, sysarg_t stat_ptr) {
  return __syscall_ret(__syscall(SYS_FSTAT, fd, stat_ptr, 0, 0, 0, 0));
}

sysarg_t __sys_rename(sysarg_t old_path_ptr, sysarg_t old_path_len,
                      sysarg_t new_path_ptr, sysarg_t new_path_len) {
  return __syscall_ret(__syscall(SYS_RENAME, old_path_ptr, old_path_len,
                                 new_path_ptr, new_path_len, 0, 0));
}

sysarg_t __sys_yield(void) {
  return __syscall_ret(__syscall(SYS_YIELD, 0, 0, 0, 0, 0, 0));
}

sysarg_t __sys_sleep(sysarg_t ms) {
  return __syscall_ret(__syscall(SYS_SLEEP, ms, 0, 0, 0, 0, 0));
}

sysarg_t __sys_deffsp(sysarg_t name_ptr, sysarg_t name_len) {
  return __syscall_ret(__syscall(SYS_DEFFSP, name_ptr, name_len, 0, 0, 0, 0));
}

sysarg_t __sys_fsync(sysarg_t fd) {
  return __syscall_ret(__syscall(SYS_FSYNC, fd, 0, 0, 0, 0, 0));
}

sysarg_t __sys_mmap(sysarg_t len, sysarg_t prot) {
  return __syscall_ret(__syscall(SYS_MMAP, len, prot, 0, 0, 0, 0));
}

sysarg_t __sys_munmap(sysarg_t addr, sysarg_t len) {
  return __syscall_ret(__syscall(SYS_MUNMAP, addr, len, 0, 0, 0, 0));
}

sysarg_t __sys_rfork(sysarg_t flags, sysarg_t stack) {
  return __syscall_ret(__syscall(SYS_RFORK, flags, stack, 0, 0, 0, 0));
}

sysarg_t __sys_exec(sysarg_t path_ptr, sysarg_t path_len, sysarg_t args_ptr,
                    sysarg_t args_len, sysarg_t env_ptr, sysarg_t env_len) {
  return __syscall_ret(__syscall(SYS_EXEC, path_ptr, path_len, args_ptr,
                                 args_len, env_ptr, env_len));
}

sysarg_t __sys_setstat(sysarg_t path_ptr, sysarg_t path_len,
                       sysarg_t changes_ptr) {
  return __syscall_ret(
      __syscall(SYS_SETSTAT, path_ptr, path_len, changes_ptr, 0, 0, 0));
}

sysarg_t __sys_fsetstat(sysarg_t fd, sysarg_t changes_ptr) {
  return __syscall_ret(__syscall(SYS_FSETSTAT, fd, changes_ptr, 0, 0, 0, 0));
}

sysarg_t __sys_futex(sysarg_t addr, sysarg_t op, sysarg_t value,
                     sysarg_t timeout_ns) {
  return __syscall_ret(__syscall(SYS_FUTEX, addr, op, value, timeout_ns, 0, 0));
}

sysarg_t __sys_notify(sysarg_t handler) {
  return __syscall_ret(__syscall(SYS_NOTIFY, handler, 0, 0, 0, 0, 0));
}

sysarg_t __sys_noted(sysarg_t saved) {
  return __syscall_ret(__syscall(SYS_NOTED, saved, 0, 0, 0, 0, 0));
}

sysarg_t __sys_noteact(sysarg_t note_ptr, sysarg_t note_len, sysarg_t action) {
  return __syscall_ret(
      __syscall(SYS_NOTEACT, note_ptr, note_len, action, 0, 0, 0));
}

sysarg_t __sys_tls(sysarg_t addr) {
  return __syscall_ret(__syscall(SYS_TLS, addr, 0, 0, 0, 0, 0));
}

sysarg_t __sys_clock(sysarg_t id) {
  return __syscall_ret(__syscall(SYS_CLOCK, id, 0, 0, 0, 0, 0));
}

sysarg_t __sys_poll(sysarg_t fds_ptr, sysarg_t nfds, sysarg_t timeout_ms) {
  return __syscall_ret(__syscall(SYS_POLL, fds_ptr, nfds, timeout_ms, 0, 0, 0));
}
