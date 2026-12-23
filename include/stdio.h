#pragma once

#include <stdarg.h>
#include <stddef.h>

#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define BUFSIZ 4096
#define P_tmpdir "/tmp"
#define FILENAME_MAX 4096
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2

typedef struct FILE FILE;
typedef long long fpos_t;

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

int fputs(const char *restrict s, FILE *restrict f);
int puts(const char *s);
int putc(int c, FILE *f);
int putchar(int c);
int getc(FILE *f);
int getchar(void);
int ungetc(int c, FILE *f);
char *fgets(char *restrict s, int n, FILE *restrict f);

int fseek(FILE *f, long offset, int whence);
long ftell(FILE *f);
void rewind(FILE *f);
int fgetpos(FILE *restrict f, fpos_t *restrict pos);
int fsetpos(FILE *f, const fpos_t *pos);

int setvbuf(FILE *restrict f, char *restrict buf, int mode, size_t size);
void setbuf(FILE *restrict f, char *restrict buf);
int feof(FILE *f);
int ferror(FILE *f);
void clearerr(FILE *f);
int fileno(FILE *f);
FILE *fdopen(int fd, const char *mode);

int printf(const char *restrict format, ...);
int fprintf(FILE *restrict stream, const char *restrict format, ...);
int sprintf(char *restrict buf, const char *restrict fmt, ...);

int snprintf(char *restrict buf, size_t size, const char *restrict fmt, ...);

int scanf(const char *restrict format, ...);
int sscanf(const char *restrict s, const char *restrict fmt, ...);

int vfprintf(FILE *restrict stream, const char *restrict format, va_list arg);
int vfscanf(FILE *restrict stream, const char *restrict format, va_list arg);
int vsnprintf(char *restrict buf, size_t size, const char *restrict fmt,
              va_list ap);
int vprintf(const char *restrict fmt, va_list ap);
int vsprintf(char *restrict buf, const char *restrict fmt, va_list ap);

int vscanf(const char *restrict fmt, va_list ap);
int vsscanf(const char *restrict s, const char *restrict fmt, va_list ap);

void perror(const char *s);
void flockfile(FILE *f);
int ftrylockfile(FILE *f);
void funlockfile(FILE *f);
int remove(const char *path);
int rename(const char *old_path, const char *new_path);
