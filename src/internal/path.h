#pragma once

#include "syscall.h"

/* Reads a small text file into `buf`, NUL-terminated. */
long __read_text(const char *path, char *buf, size_t cap);

/* The working directory, without the trailing newline. Returns its length. */
long __getcwd(char buf[__PATH_MAX]);
