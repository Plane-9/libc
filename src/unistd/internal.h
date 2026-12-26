#pragma once

#include <stddef.h>
#include <sys/types.h>

/* Writes prefix, decimal n and suffix to `out`; returns the length. */
size_t __join_num(char *out, const char *prefix, unsigned long n,
                  const char *suffix);

int __in_group(gid_t gid);

/* Takes the bits of the umask out of `mode`. */
mode_t __masked(mode_t mode);
