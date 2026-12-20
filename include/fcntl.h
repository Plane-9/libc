#pragma once

/* Plane9 values, not Linux ones. */
#define O_RDONLY 1
#define O_WRONLY 2
#define O_RDWR   3
#define O_CREAT  4
#define O_TRUNC  8
#define O_APPEND 16
#define O_EXCL   32

int open(const char *path, int flags, ...);
