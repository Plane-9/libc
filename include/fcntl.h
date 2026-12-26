#pragma once

/* Plane9 values, not Linux ones. */
#define O_RDONLY 1
#define O_WRONLY 2
#define O_RDWR   3
#define O_CREAT  4
#define O_TRUNC  8
#define O_APPEND 16
#define O_EXCL   32
#define O_CLOEXEC 64
/* Only for fcntl on sockets. */
#define O_NONBLOCK 2048

#define O_ACCMODE 3

#define F_DUPFD 0
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define F_DUPFD_CLOEXEC 1030

#define FD_CLOEXEC 1

int open(const char *path, int flags, ...);
int fcntl(int fd, int cmd, ...);
