#pragma once

#include <stddef.h>
#include <stdint.h>

#define __OPEN_FLAG_READ 1
#define __OPEN_FLAG_WRITE 2
#define __OPEN_FLAG_CREATE 4
#define __OPEN_FLAG_TRUNC 8
#define __OPEN_FLAG_APPEND 16
#define __OPEN_FLAG_EXCL 32
#define __OPEN_FLAG_CLOEXEC 64
#define __OPEN_FLAG_MODE 128

#define __FUTEX_OPS_WAIT 0
#define __FUTEX_OPS_WAKE 1
#define __FUTEX_NO_TIMEOUT UINT64_MAX

#define __MMAP_PROT_READ 1
#define __MMAP_PROT_WRITE 2
#define __MMAP_PROT_EXEC 4 /* W and X together => EINVAL */

#define __AUX_END 0
#define __AUX_TLS 1
#define __AUX_TLS_FILE_SIZE 2
#define __AUX_TLS_SIZE 3
#define __AUX_TLS_ALIGN 4

#define __EXIT_FLAGS_THREAD 1
#define __EXIT_FLAGS_CLEAR 2
#define __EXIT_FLAGS_UNMAP 4
#define __EXIT_FLAGS_NOTE 8

#define __NOTE_DEFAULT 0
#define __NOTE_IGNORE 1
#define __NOTE_CATCH 2
#define __NOTE_READ UINT64_MAX

#define __RFORK_FLAGS_RFPROC 1
#define __RFORK_FLAGS_RFFD 2
#define __RFORK_FLAGS_RFNS 4
#define __RFORK_FLAGS_RFNOWAIT 8
#define __RFORK_FLAGS_RFMEM 16
#define __RFORK_FLAGS_RFNOTEG 32
#define __RFORK_FLAGS_RFTLS 64

#define __CLOCK_REALTIME 0
#define __CLOCK_MONOTONIC 1

#define __SETSTAT_MODE 1
#define __SETSTAT_UID 2
#define __SETSTAT_GID 4
#define __SETSTAT_SIZE 8
#define __SETSTAT_MTIME 16
#define __SETSTAT_ALL 31

#define __KIND_FILE 1
#define __KIND_DIR 2
#define __KIND_SYMLINK 3
#define __KIND_ATTACHMENT 4
#define __KIND_DEVICE 5
#define __KIND_PIPE 6

#define __CURRENT_OFFSET UINT64_MAX

#define __PATH_MAX 4096
#define __NAME_MAX 255
#define __NOTE_MAX 128

typedef struct __fdmap {
  uint64_t from;
  uint64_t to;
} __fdmap_t;

typedef struct __stat {
  uint32_t struct_size;
  uint32_t kind;
  uint64_t size;
  uint32_t mode;
  uint32_t nlink;
  uint64_t ino;
  uint64_t dev;
  uint64_t mtime;
  uint64_t ctime;
  uint32_t uid;
  uint32_t gid;
} __stat_t;

typedef struct __stat_changes {
  uint32_t mask;
  uint32_t mode;
  uint32_t uid;
  uint32_t gid;
  uint64_t size;
  uint64_t mtime;
} __stat_changes_t;

typedef struct __dirent {
  uint32_t kind;
  uint32_t name_len;
  uint64_t size; /* always 0: use stat */
  uint64_t ino;
  char name[__NAME_MAX + 1];
} __dirent_t;

_Static_assert(sizeof(__dirent_t) == 280, "kernel DirEntry is 280 bytes");
_Static_assert(sizeof(__stat_changes_t) == 32, "kernel StatChanges layout");
_Static_assert(sizeof(__fdmap_t) == 16, "kernel fdmap pair layout");

_Noreturn void __exit(int32_t code, uint32_t flags);
/* Ends the process as if the note had killed it. */
_Noreturn void __exit_note(const char *note, size_t len);

int64_t __write(uint32_t fd, const void *buf, size_t len, uint64_t offset);
int64_t __read(uint32_t fd, void *buf, size_t len, uint64_t offset);

int64_t __open(const char *path, uint32_t flags);
/* Like __open, with the permissions of a file it creates. */
int64_t __open_mode(const char *path, uint32_t flags, uint32_t mode);
int64_t __close(uint32_t fd);
/* Returns the new position; whence is SEEK_SET, SEEK_CUR or SEEK_END. */
int64_t __seek(uint32_t fd, int64_t offset, int whence);
void *__brk(void *addr);

int64_t __exec(const char *path, const char *args, size_t args_len,
               const char *env, size_t env_len);

size_t __argv_pack(const char *const *argv, char *buf, size_t cap);

int64_t __create(const char *path, const char *args, size_t args_len);
int64_t __create_file(const char *path, int has_size, uint64_t size);
int64_t __create_dir(const char *path, uint32_t mode);
int64_t __create_symlink(const char *path, const char *target);
int64_t __create_attachment(const char *path, const char *provider,
                            const char *args);

int64_t __remove(const char *path);
int64_t __readsym(const char *path, char buf[__PATH_MAX]);
int64_t __pipe(uint32_t fds[2], uint32_t flags);
/* Sets the fd flags unless `flags` is UINT64_MAX; returns the old ones. */
int64_t __fdflags(uint32_t fd, uint64_t flags);
int64_t __stat(const char *path, __stat_t *st);
int64_t __fstat(uint32_t fd, __stat_t *st);
int64_t __rename(const char *old_path, const char *new_path);
int64_t __yield(void);
int64_t __sleep(uint64_t ms);
int64_t __deffsp(const char *name);
int64_t __fsync(uint32_t fd);
void *__mmap(size_t len, uint32_t prot);
int64_t __munmap(void *addr, size_t len);

int64_t __rfork(uint32_t flags, void *stack);

int64_t __setstat(const char *path, const __stat_changes_t *changes);
int64_t __fsetstat(uint32_t fd, const __stat_changes_t *changes);

int64_t __futex(const volatile uint32_t *addr, uint32_t op, uint32_t value,
                uint64_t timeout_ns);

int64_t __notify(void (*handler)(void));
int64_t __noted(const void *saved);
/* Sets what a note does, one of __NOTE_*, and returns what it did. */
int64_t __noteact(const char *note, uint64_t action);
int64_t __tls(void *addr);
int64_t __poll(void *fds, size_t nfds, uint64_t timeout_ms);
/* Nanoseconds of a __CLOCK_* clock. */
int64_t __clock(uint32_t id);
