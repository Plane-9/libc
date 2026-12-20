#pragma once

#include <stdarg.h>
#include <stddef.h>

#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
#define EOF (-1)
#define BUFSIZ 8192

typedef struct FILE FILE;

extern FILE *stdin;
extern FILE *stdout;
extern FILE *stderr;

#define stdin stdin
#define stdout stdout
#define stderr stderr

FILE *fopen(const char *restrict filename, const char *restrict mode);
FILE *freopen(const char *restrict filename, const char *restrict mode,
              FILE *restrict stream);
int fclose(FILE *stream);

size_t fwrite(const void *restrict ptr, size_t size, size_t nmemb,
              FILE *restrict f);
size_t fread(void *restrict ptr, size_t size, size_t nmemb, FILE *restrict f);

int fputc(int c, FILE *f);
int fgetc(FILE *f);

int fflush(FILE *f);

int ungetc(int c, FILE *f);

int printf(const char *restrict format, ...);
int scanf(const char *restrict format, ...);

int vfprintf(FILE *restrict stream, const char *restrict format, va_list arg);
int vfscanf(FILE *restrict stream, const char *restrict format, va_list arg);
