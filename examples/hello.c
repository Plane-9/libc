#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int total, failed;

#define CHECK(cond)                                                            \
  do {                                                                         \
    total++;                                                                   \
    if (!(cond)) {                                                             \
      failed++;                                                                \
      fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond);                  \
    }                                                                          \
  } while (0)

#define CHECK_STR(got, want)                                                   \
  do {                                                                         \
    total++;                                                                   \
    const char *g_ = (got), *w_ = (want);                                      \
    if (strcmp(g_, w_) != 0) {                                                 \
      failed++;                                                                \
      fprintf(stderr, "FAIL line %d: got \"%s\", want \"%s\"\n", __LINE__, g_, \
              w_);                                                             \
    }                                                                          \
  } while (0)

static void section(const char *name) { printf("-- %s\n", name); }

/* ---------------------------------------------------------------- */

static void test_printf(void) {
  section("printf");
  char b[128];

  snprintf(b, sizeof b, "%5d|%-5d|%05d", 42, 42, 42);
  CHECK_STR(b, "   42|42   |00042");
  snprintf(b, sizeof b, "%x %X %o %#x %#o", 255, 255, 8, 255, 8);
  CHECK_STR(b, "ff FF 10 0xff 010");
  snprintf(b, sizeof b, "%+d % d %d", 5, 5, -5);
  CHECK_STR(b, "+5  5 -5");
  snprintf(b, sizeof b, "%u", (unsigned)-1);
  CHECK_STR(b, "4294967295");
  snprintf(b, sizeof b, "%lld", (long long)LLONG_MIN);
  CHECK_STR(b, "-9223372036854775808");
  snprintf(b, sizeof b, "%zu %ld", (size_t)123456789, -7L);
  CHECK_STR(b, "123456789 -7");
  snprintf(b, sizeof b, "%s|%10s|%-10s|%.3s", "abc", "right", "left",
           "truncate");
  CHECK_STR(b, "abc|     right|left      |tru");
  snprintf(b, sizeof b, "%c%c%c %%", 'x', 'y', 'z');
  CHECK_STR(b, "xyz %");
  snprintf(b, sizeof b, "%*d|%-*d|%.*s", 4, 7, 4, 7, 2, "hello");
  CHECK_STR(b, "   7|7   |he");
  snprintf(b, sizeof b, "%hhd %hd", (int)300, (int)70000);
  CHECK_STR(b, "44 4464");
  snprintf(b, sizeof b, "%p", (void *)0x1234);
  CHECK_STR(b, "0x1234");

  char small[4];
  int r = snprintf(small, sizeof small, "abcdefgh");
  CHECK(r == 8);
  CHECK_STR(small, "abc");

  int n = 0;
  snprintf(b, sizeof b, "abcde%n", &n);
  CHECK(n == 5);

  /* Output without a trailing newline must still appear on flush. */
  printf("no newline yet... ");
  fflush(stdout);
  printf("done\n");
}

static void test_scanf(void) {
  section("sscanf");
  int a, c;
  char s[32], t[32];
  unsigned u;

  CHECK(sscanf("42 hello 0x1F", "%d %31s %i", &a, s, &c) == 3);
  CHECK(a == 42);
  CHECK_STR(s, "hello");
  CHECK(c == 31);

  CHECK(sscanf("abc123", "%31[a-z]%d", s, &a) == 2);
  CHECK_STR(s, "abc");
  CHECK(a == 123);

  CHECK(sscanf("key=value", "%31[^=]=%31s", s, t) == 2);
  CHECK_STR(s, "key");
  CHECK_STR(t, "value");

  CHECK(sscanf("10,20", "%d,%d", &a, &c) == 2);
  CHECK(a == 10 && c == 20);

  CHECK(sscanf("ff 777", "%x %o", &u, &c) == 2);
  CHECK(u == 255 && c == 511);

  CHECK(sscanf("12345", "%2d%n", &a, &c) == 1);
  CHECK(a == 12 && c == 2);

  CHECK(sscanf("skip 9", "%*s %d", &a) == 1);
  CHECK(a == 9);

  CHECK(sscanf("xyz", "%d", &a) == 0); /* matching failure */
  CHECK(sscanf("", "%d", &a) == EOF);  /* input failure */
}

static void test_strtol(void) {
  section("strtol / atoi");
  char *end;

  CHECK(strtol("  -123abc", &end, 10) == -123);
  CHECK(*end == 'a');
  CHECK(strtol("0x1f", NULL, 0) == 31);
  CHECK(strtol("0755", NULL, 0) == 493);
  CHECK(strtol("zz", NULL, 36) == 35 * 36 + 35);
  CHECK(strtoul("ff", NULL, 16) == 255);
  CHECK(strtoul("-1", NULL, 10) == ULONG_MAX);
  CHECK(strtoll("-9223372036854775808", NULL, 10) == LLONG_MIN);

  errno = 0;
  CHECK(strtol("99999999999999999999", NULL, 10) == LONG_MAX);
  CHECK(errno == ERANGE);

  const char *none = "hello";
  strtol(none, &end, 10);
  CHECK(end == none);

  CHECK(atoi("  77 ") == 77);
  CHECK(atol("-5") == -5);
  CHECK(abs(-9) == 9 && labs(-9L) == 9);
  div_t d = div(17, 5);
  CHECK(d.quot == 3 && d.rem == 2);
}

static void test_string(void) {
  section("string");
  char b[64];

  CHECK(strlen("hello") == 5);
  CHECK(strcmp("abc", "abd") < 0 && strcmp("b", "a") > 0 &&
        strcmp("x", "x") == 0);
  CHECK(strncmp("abcdef", "abcxyz", 3) == 0);
  CHECK(strncmp("abcdef", "abcxyz", 4) != 0);

  strcpy(b, "foo");
  strcat(b, "bar");
  CHECK_STR(b, "foobar");
  strncat(b, "bazqux", 3);
  CHECK_STR(b, "foobarbaz");

  memset(b, 'x', sizeof b);
  strncpy(b, "hi", 5); /* pads with NULs */
  CHECK(b[0] == 'h' && b[1] == 'i' && b[2] == 0 && b[4] == 0 && b[5] == 'x');

  CHECK_STR(strchr("hello", 'l'), "llo");
  CHECK_STR(strrchr("hello", 'l'), "lo");
  CHECK(strchr("hello", 'z') == NULL);
  CHECK(*strchr("hello", '\0') == '\0');
  CHECK_STR(strstr("find the needle here", "needle"), "needle here");
  CHECK(strstr("abc", "zzz") == NULL);
  CHECK(strspn("aabbcc", "ab") == 4);
  CHECK(strcspn("hello world", " ") == 5);
  CHECK_STR(strpbrk("hello", "xyl"), "llo");

  strcpy(b, "0123456789");
  memmove(b + 2, b, 5); /* overlapping, forward */
  CHECK_STR(b, "0101234789");
  memmove(b, b + 3, 4); /* overlapping, backward */
  CHECK(memcmp(b, "1234", 4) == 0);
  CHECK(memchr("abcdef", 'd', 6) != NULL);

  char line[] = " one,two;;three ";
  char *save, *tok = strtok_r(line, ",; ", &save);
  CHECK_STR(tok, "one");
  CHECK_STR(strtok_r(NULL, ",; ", &save), "two");
  CHECK_STR(strtok_r(NULL, ",; ", &save), "three");
  CHECK(strtok_r(NULL, ",; ", &save) == NULL);

  char *dup = strdup("duplicate");
  CHECK(dup && strcmp(dup, "duplicate") == 0);
  free(dup);
  char *nd = strndup("truncated", 5);
  CHECK(nd && strcmp(nd, "trunc") == 0);
  free(nd);

  CHECK(strlen(strerror(ENOENT)) > 0);
  CHECK_STR(strerror(ENOENT), "No such file or directory");
}

static void test_ctype(void) {
  section("ctype");
  CHECK(isalpha('a') && isalpha('Z') && !isalpha('1') && !isalpha(EOF));
  CHECK(isdigit('0') && !isdigit('a'));
  CHECK(isalnum('x') && isalnum('5') && !isalnum('_'));
  CHECK(isspace(' ') && isspace('\n') && isspace('\t') && !isspace('x'));
  CHECK(isupper('A') && !isupper('a') && islower('a') && !islower('A'));
  CHECK(isxdigit('f') && isxdigit('F') && isxdigit('9') && !isxdigit('g'));
  CHECK(ispunct('!') && !ispunct('a') && isprint(' ') && !isgraph(' '));
  CHECK(iscntrl('\0') && iscntrl(127) && !iscntrl('a'));
  CHECK(toupper('q') == 'Q' && tolower('Q') == 'q' && toupper('1') == '1');
}

static int cmp_int(const void *a, const void *b) {
  int x = *(const int *)a, y = *(const int *)b;
  return (x > y) - (x < y);
}

static void test_stdlib(void) {
  section("qsort / bsearch / rand");
  int v[] = {9, 3, 7, 1, 8, 2, 5, 3, 0, 6};
  int n = (int)(sizeof v / sizeof v[0]);
  qsort(v, (size_t)n, sizeof v[0], cmp_int);
  int sorted = 1;
  for (int i = 1; i < n; i++)
    if (v[i - 1] > v[i])
      sorted = 0;
  CHECK(sorted);

  int key = 7;
  int *hit = bsearch(&key, v, (size_t)n, sizeof v[0], cmp_int);
  CHECK(hit && *hit == 7);
  key = 4;
  CHECK(bsearch(&key, v, (size_t)n, sizeof v[0], cmp_int) == NULL);

  srand(42);
  int r1 = rand(), r2 = rand();
  srand(42);
  CHECK(rand() == r1 && rand() == r2); /* same seed, same sequence */
  CHECK(r1 >= 0 && r2 >= 0 && r1 <= RAND_MAX);

  int distinct = 0;
  srand(1);
  int first = rand();
  for (int i = 0; i < 100; i++)
    if (rand() != first)
      distinct++;
  CHECK(distinct > 90);

  CHECK(getenv("DOES_NOT_EXIST_123") == NULL);
}

static void test_malloc(void) {
  section("malloc / calloc / realloc / free");

  int *a = malloc(1000 * sizeof *a);
  CHECK(a != NULL && ((uintptr_t)a % 16) == 0);
  for (int i = 0; i < 1000; i++)
    a[i] = i * 3;

  a = realloc(a, 5000 * sizeof *a);
  CHECK(a != NULL);
  int ok = 1;
  for (int i = 0; i < 1000; i++)
    if (a[i] != i * 3)
      ok = 0;
  CHECK(ok); /* data survives growth */
  free(a);

  unsigned char *z = malloc(256);
  memset(z, 0xAA, 256);
  free(z);
  z = calloc(64, 4); /* may reuse the dirty block above */
  ok = 1;
  for (int i = 0; i < 256; i++)
    if (z[i] != 0)
      ok = 0;
  CHECK(ok);
  free(z);

  CHECK(calloc(SIZE_MAX / 2, 4) == NULL); /* overflow must fail */
  CHECK(realloc(NULL, 32) != NULL);

  /* Churn: allocate, free in a scrambled order, allocate again. */
  void *p[64];
  for (int i = 0; i < 64; i++) {
    p[i] = malloc((size_t)(i * 37 % 500 + 1));
    CHECK(p[i] != NULL);
    memset(p[i], i, (size_t)(i * 37 % 500 + 1));
  }
  for (int i = 0; i < 64; i += 2)
    free(p[i]);
  for (int i = 1; i < 64; i += 2)
    free(p[i]);
  void *big = malloc(100000); /* must be satisfiable after coalescing/growth */
  CHECK(big != NULL);
  free(big);
}

static void test_time(void) {
  section("time");
  char b[80];
  struct tm tm;

  time_t t = 0;
  CHECK(gmtime_r(&t, &tm) != NULL);
  strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S %a", &tm);
  CHECK_STR(b, "1970-01-01 00:00:00 Thu");

  t = 951782400; /* 2000-02-29 00:00:00 UTC, a leap day */
  gmtime_r(&t, &tm);
  CHECK(tm.tm_year == 100 && tm.tm_mon == 1 && tm.tm_mday == 29);
  CHECK(tm.tm_wday == 2 && tm.tm_yday == 59);
  strftime(b, sizeof b, "%A %B %d %j %F %T", &tm);
  CHECK_STR(b, "Tuesday February 29 060 2000-02-29 00:00:00");

  t = -1;
  gmtime_r(&t, &tm);
  strftime(b, sizeof b, "%F %T", &tm);
  CHECK_STR(b, "1969-12-31 23:59:59");

  asctime_r(&tm, b);
  CHECK_STR(b, "Wed Dec 31 23:59:59 1969\n");

  /* mktime/timegm normalise out-of-range fields. */
  struct tm n = {.tm_year = 124, .tm_mon = 11, .tm_mday = 32};
  CHECK(timegm(&n) == 1735689600); /* 2025-01-01 00:00:00 UTC */
  CHECK(n.tm_year == 125 && n.tm_mon == 0 && n.tm_mday == 1);

  time_t back = timegm(&n);
  gmtime_r(&back, &tm);
  CHECK(tm.tm_year == n.tm_year && tm.tm_yday == 0);

  CHECK(difftime(10, 4) == 6.0);

  time_t t1 = time(NULL), t2 = time(NULL);
  CHECK(t1 > 1700000000 && t2 >= t1);

  struct timespec ts;
  CHECK(timespec_get(&ts, TIME_UTC) == TIME_UTC);
  CHECK(ts.tv_nsec >= 0 && ts.tv_nsec < 1000000000L);

  clock_t c1 = clock();
  clock_t c2 = clock();
  CHECK(c1 != (clock_t)-1 && c2 >= c1);

  time_t now = time(NULL);
  localtime_r(&now, &tm);
  strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S", &tm);
  printf("   now (UTC): %s\n", b);
}

static void test_files(void) {
  section("file I/O");
  const char *path = "libc_test.tmp";
  const char *path2 = "libc_test2.tmp";
  char buf[64], line[32];

  errno = 0;
  CHECK(fopen("/definitely/not/here", "r") == NULL);
  CHECK(errno == ENOENT);

  FILE *f = fopen(path, "w");
  if (!f) {
    printf("   skipped: cannot create %s (%s)\n", path, strerror(errno));
    return;
  }
  fprintf(f, "line one\nline two\n%d\n", 12345);
  fputs("tail", f);
  fputc('!', f);
  CHECK(fclose(f) == 0);

  f = fopen(path, "r");
  CHECK(f != NULL);
  if (!f)
    return;

  CHECK(fgets(line, sizeof line, f) != NULL);
  CHECK_STR(line, "line one\n");
  long pos = ftell(f);
  CHECK(pos == 9);
  CHECK(fgets(line, sizeof line, f) != NULL);
  CHECK_STR(line, "line two\n");

  CHECK(fseek(f, pos, SEEK_SET) == 0);
  CHECK(fgets(line, sizeof line, f) != NULL);
  CHECK_STR(line, "line two\n");

  CHECK(fseek(f, -5, SEEK_END) == 0);
  char tail[8] = {0};
  CHECK(fread(tail, 1, 5, f) == 5);
  CHECK_STR(tail, "tail!");
  CHECK(fgetc(f) == EOF && feof(f));

  rewind(f);
  CHECK(!feof(f));
  int c = fgetc(f);
  CHECK(c == 'l');
  CHECK(ungetc(c, f) == c);
  CHECK(fgetc(f) == 'l');
  CHECK(fclose(f) == 0);

  f = fopen(path, "a");
  CHECK(f != NULL);
  if (f) {
    fputs("\nmore", f);
    CHECK(fclose(f) == 0);
  }
  f = fopen(path, "r");
  if (f) {
    CHECK(fseek(f, 0, SEEK_END) == 0);
    CHECK(ftell(f) == 34); /* 29 original + 5 appended */
    rewind(f);
    CHECK(fread(buf, 1, sizeof buf, f) == 34);
    CHECK(memcmp(buf + 29, "\nmore", 5) == 0);
    fclose(f);
  }

  f = fopen(path, "w+");
  if (f) {
    fputs("abcdef", f);
    CHECK(fseek(f, 2, SEEK_SET) == 0);
    CHECK(fgetc(f) == 'c');
    fclose(f);
  }

  CHECK(rename(path, path2) == 0);
  CHECK(fopen(path, "r") == NULL);
  CHECK(remove(path2) == 0);
  CHECK(fopen(path2, "r") == NULL);
}

static void test_misc(void) {
  section("misc");
  printf("   isatty(0/1/2) = %d/%d/%d\n", isatty(0), isatty(1), isatty(2));
  errno = 0;
  CHECK(isatty(99) == 0 && errno != 0);

  fprintf(stderr, "   (this line goes to stderr)\n");
  errno = ENOENT;
  perror("   perror test");
}

static void test_interactive(void) {
  section("interactive scanf");
  char name[32];
  int age = -1;
  printf("Name: ");
  if (scanf("%31s", name) != 1) {
    printf("no input\n");
    return;
  }
  printf("Age: ");
  if (scanf("%d", &age) != 1) {
    printf("bad age\n");
    return;
  }
  printf("Hello %s, you are %d.\n", name, age);
}

int main(int argc, char **argv) {
  int interactive = argc > 1 && strcmp(argv[1], "-i") == 0;
  const char *who = (argc > 1 && !interactive) ? argv[1] : "Plane9";

  printf("Hello, %s!\n", who);
  printf("argc = %d\n", argc);
  for (int i = 0; i < argc; i++)
    printf("  argv[%d] = \"%s\"\n", i, argv[i]);

  test_printf();
  test_scanf();
  test_strtol();
  test_string();
  test_ctype();
  test_stdlib();
  test_malloc();
  test_time();
  test_files();
  test_misc();
  if (interactive)
    test_interactive();

  printf("\n%d checks, %d failed\n", total, failed);
  return failed ? 1 : 0;
}
