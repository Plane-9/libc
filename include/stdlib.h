#pragma once

#include <stddef.h>

_Noreturn void exit(int status);
_Noreturn void _exit(int status);

void *malloc(size_t size);
void free(void *ptr);
void *calloc(size_t num, size_t size);
void *realloc(void *ptr, size_t new_size);
