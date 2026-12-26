#pragma once

typedef long unsigned int sysarg_t;

#define SYS_EXIT 0
#define SYS_WRITE 1
#define SYS_READ 2
#define SYS_OPEN 3
#define SYS_CLOSE 4
#define SYS_BRK 5
#define SYS_SPAWN 6
#define SYS_SEEK 7
#define SYS_CREATE 8
#define SYS_REMOVE 9
#define SYS_READSYM 10
#define SYS_PIPE 13
#define SYS_STAT 15
#define SYS_FSTAT 16
#define SYS_RENAME 17
#define SYS_YIELD 19
#define SYS_SLEEP 20
#define SYS_DEFFSP 22
#define SYS_FSYNC 23
#define SYS_MMAP 24
#define SYS_MUNMAP 25
#define SYS_RFORK 26
#define SYS_EXEC 27
#define SYS_SETSTAT 28
#define SYS_FUTEX 29
#define SYS_NOTIFY 30
#define SYS_NOTED 31
#define SYS_TLS 32
#define SYS_CLOCK 33
#define SYS_POLL 34
#define SYS_FDFLAGS 35
#define SYS_FSETSTAT 36
#define SYS_NOTEACT 37

sysarg_t __syscall(sysarg_t num, sysarg_t a, sysarg_t b, sysarg_t c, sysarg_t d,
                   sysarg_t e, sysarg_t f);

/* Turns a negative kernel return into errno and -1. */
sysarg_t __syscall_ret(sysarg_t ret);

sysarg_t __sys_exit(sysarg_t code, sysarg_t flags);
sysarg_t __sys_exit_note(sysarg_t note_ptr, sysarg_t note_len);
sysarg_t __sys_write(sysarg_t fd, sysarg_t buf, sysarg_t buf_len,
                     sysarg_t offset);
sysarg_t __sys_read(sysarg_t fd, sysarg_t buf, sysarg_t buf_len,
                    sysarg_t offset);
sysarg_t __sys_open(sysarg_t path_ptr, sysarg_t path_len, sysarg_t flags,
                    sysarg_t mode);
sysarg_t __sys_close(sysarg_t fd);
sysarg_t __sys_seek(sysarg_t fd, sysarg_t offset, sysarg_t whence);
sysarg_t __sys_brk(sysarg_t addr);
sysarg_t __sys_spawn(sysarg_t args_ptr);
sysarg_t __sys_create(sysarg_t path_ptr, sysarg_t path_len, sysarg_t args_ptr,
                      sysarg_t args_len);
sysarg_t __sys_remove(sysarg_t path_ptr, sysarg_t path_len);
sysarg_t __sys_readsym(sysarg_t path_ptr, sysarg_t path_len, sysarg_t buf_ptr);
sysarg_t __sys_pipe(sysarg_t fds_ptr, sysarg_t flags);
sysarg_t __sys_fdflags(sysarg_t fd, sysarg_t flags);
sysarg_t __sys_stat(sysarg_t path_ptr, sysarg_t path_len, sysarg_t stat_ptr);
sysarg_t __sys_fstat(sysarg_t fd, sysarg_t stat_ptr);
sysarg_t __sys_rename(sysarg_t old_path_ptr, sysarg_t old_path_len,
                      sysarg_t new_path_ptr, sysarg_t new_path_len);
sysarg_t __sys_yield(void);
sysarg_t __sys_sleep(sysarg_t ms);
sysarg_t __sys_deffsp(sysarg_t name_ptr, sysarg_t name_len);
sysarg_t __sys_fsync(sysarg_t fd);
sysarg_t __sys_mmap(sysarg_t len, sysarg_t prot);
sysarg_t __sys_munmap(sysarg_t addr, sysarg_t len);
sysarg_t __sys_rfork(sysarg_t flags, sysarg_t stack);
sysarg_t __sys_exec(sysarg_t path_ptr, sysarg_t path_len, sysarg_t args_ptr,
                    sysarg_t args_len, sysarg_t env_ptr, sysarg_t env_len);
sysarg_t __sys_setstat(sysarg_t path_ptr, sysarg_t path_len,
                       sysarg_t changes_ptr);
sysarg_t __sys_fsetstat(sysarg_t fd, sysarg_t changes_ptr);
sysarg_t __sys_futex(sysarg_t addr, sysarg_t op, sysarg_t value,
                     sysarg_t timeout_ns);
sysarg_t __sys_notify(sysarg_t handler);
sysarg_t __sys_noted(sysarg_t saved);
sysarg_t __sys_noteact(sysarg_t note_ptr, sysarg_t note_len, sysarg_t action);
sysarg_t __sys_tls(sysarg_t addr);
sysarg_t __sys_clock(sysarg_t id);
sysarg_t __sys_poll(sysarg_t fds_ptr, sysarg_t nfds, sysarg_t timeout_ms);
