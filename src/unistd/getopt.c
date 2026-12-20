#include <stdio.h>
#include <string.h>
#include <unistd.h>

char *optarg;
int optind = 1, opterr = 1, optopt;

int getopt(int argc, char *const argv[], const char *optstring) {
  static int pos = 1;

  if (optind == 0) {
    optind = 1;
    pos = 1;
  }
  optarg = NULL;
  if (optind >= argc)
    return -1;

  const char *arg = argv[optind];
  if (!arg || arg[0] != '-' || !arg[1])
    return -1;
  if (strcmp(arg, "--") == 0) {
    optind++;
    return -1;
  }

  int c = (unsigned char)arg[pos++];
  const char *spec = c == ':' ? NULL : strchr(optstring, c);
  int last = !arg[pos];
  int quiet = optstring[0] == ':';

  if (spec && spec[1] == ':') {
    if (!last)
      optarg = (char *)arg + pos;
    else if (optind + 1 < argc)
      optarg = argv[++optind];
    optind++;
    pos = 1;
    if (optarg)
      return c;
    optopt = c;
    if (opterr && !quiet)
      fprintf(stderr, "%s: option requires an argument -- %c\n", argv[0], c);
    return quiet ? ':' : '?';
  }

  if (last) {
    optind++;
    pos = 1;
  }
  if (spec)
    return c;
  optopt = c;
  if (opterr && !quiet)
    fprintf(stderr, "%s: invalid option -- %c\n", argv[0], c);
  return '?';
}
