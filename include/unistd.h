#pragma once

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

#define F_ULOCK 0
#define F_LOCK 1
#define F_TLOCK 2
#define F_TEST 3

#define L_cuserid 32

#define _POSIX_VERSION 200809L

#define _SC_ARG_MAX 0
#define _SC_CLK_TCK 2
#define _SC_NGROUPS_MAX 3
#define _SC_OPEN_MAX 4
#define _SC_VERSION 29
#define _SC_PAGESIZE 30
#define _SC_PAGE_SIZE _SC_PAGESIZE
#define _SC_GETPW_R_SIZE_MAX 70
#define _SC_HOST_NAME_MAX 180

#define _PC_LINK_MAX 0
#define _PC_NAME_MAX 3
#define _PC_PATH_MAX 4
#define _PC_PIPE_BUF 5

#define _CS_PATH 0

typedef long ssize_t;

extern char **environ;
extern char *optarg;
extern int optind, opterr, optopt;
int getopt(int argc, char *const argv[], const char *optstring);

int access(const char *path, int amode);
unsigned int alarm(unsigned int seconds);
int brk(void *addr);
int chdir(const char *path);
int chroot(const char *path);
int chown(const char *path, uid_t owner, gid_t group);
int close(int fd);
size_t confstr(int name, char *buf, size_t len);
char *crypt(const char *key, const char *salt);
char *ctermid(char *buf);
char *cuserid(char *buf);
int dup(int fd);
int dup2(int fd, int fd2);
void encrypt(char block[64], int edflag);
int execl(const char *path, const char *arg, ...);
int execle(const char *path, const char *arg, ...);
int execlp(const char *file, const char *arg, ...);
int execv(const char *path, char *const argv[]);
int execve(const char *path, char *const argv[], char *const envp[]);
int execvp(const char *file, char *const argv[]);
_Noreturn void _exit(int status);
int fchown(int fd, uid_t owner, gid_t group);
int fchdir(int fd);
int fdatasync(int fd);
pid_t fork(void);
long int fpathconf(int fd, int name);
int fsync(int fd);
int ftruncate(int fd, off_t length);
char *getcwd(char *buf, size_t size);
int getdtablesize(void);
gid_t getegid(void);
uid_t geteuid(void);
gid_t getgid(void);
int getgroups(int size, gid_t list[]);
long gethostid(void);
char *getlogin(void);
pid_t getpgid(pid_t pid);
pid_t getpgrp(void);
pid_t getpid(void);
pid_t getppid(void);
pid_t getsid(pid_t pid);
uid_t getuid(void);
char *getwd(char *buf);
int isatty(int fd);
int lchown(const char *path, uid_t owner, gid_t group);
int link(const char *path1, const char *path2);
int lockf(int fd, int cmd, off_t len);
off_t lseek(int fd, off_t offset, int whence);
int nice(int inc);
long int pathconf(const char *path, int name);
int pause(void);
int pipe(int fd[2]);
/* The only flag is O_CLOEXEC. */
int pipe2(int fd[2], int flags);
ssize_t pread(int fd, void *buf, size_t len, off_t offset);
int pthread_atfork(void (*prepare)(void), void (*parent)(void),
                   void (*child)(void));
ssize_t pwrite(int fd, const void *buf, size_t len, off_t offset);
ssize_t read(int fd, void *buf, size_t len);
ssize_t readlink(const char *path, char *buf, size_t bufsiz);
int rmdir(const char *path);
void *sbrk(intptr_t increment);
int setgid(gid_t gid);
int setpgid(pid_t pid, pid_t pgid);
pid_t setpgrp(void);
int setregid(gid_t rgid, gid_t egid);
int setreuid(uid_t ruid, uid_t euid);
pid_t setsid(void);
int setuid(uid_t uid);
unsigned int sleep(unsigned int seconds);
void swab(const void *src, void *dest, ssize_t n);
int symlink(const char *path1, const char *path2);
void sync(void);
long int sysconf(int name);
pid_t tcgetpgrp(int fd);
int tcsetpgrp(int fd, pid_t pgrp);
int truncate(const char *path, off_t length);
char *ttyname(int fd);
int ttyname_r(int fd, char *buf, size_t buflen);
useconds_t ualarm(useconds_t usec, useconds_t interval);
int unlink(const char *path);
int usleep(useconds_t usec);
pid_t vfork(void);
ssize_t write(int fd, const void *buf, size_t len);

int gethostname(char *name, size_t len);
