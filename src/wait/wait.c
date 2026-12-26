#include "internal/path.h"
#include "unistd/internal.h"
#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

/* `end` is the exit code, followed by the note if one ended the child. */
static int encode(const char *end) {
  char *note;
  long code = strtol(end, &note, 10);
  if (*note != ' ')
    return (int)(code & 0xff) << 8;
  note++;
  int sig = __note_signal(note, strcspn(note, "\n"));
  return sig ? sig : SIGTERM;
}

/* A file with no such child to wait for does not exist. */
static int read_wait(const char *path, char *text, size_t cap) {
  if (__read_text(path, text, cap) < 0) {
    if (errno == ENOENT)
      errno = ECHILD;
    return -1;
  }
  return 0;
}

pid_t waitpid(pid_t pid, int *status, int options) {
  if (options & ~(WNOHANG | WUNTRACED | WCONTINUED)) {
    errno = EINVAL;
    return -1;
  }
  int nohang = options & WNOHANG;
  const char *suffix = nohang ? ".nohang" : "";
  if (pid == 0 && (pid = -getpgrp()) > 0)
    return -1;

  char path[48], text[__NOTE_MAX + 48];
  if (pid == -1) {
    strcpy(path, "/proc/self/wait/any");
    strcat(path, suffix);
  } else if (pid < 0) {
    __join_num(path, "/proc/self/wait/g", (unsigned)-pid, suffix);
  } else {
    __join_num(path, "/proc/self/wait/", (unsigned)pid, suffix);
  }
  if (read_wait(path, text, sizeof text) < 0)
    return -1;

  char *end = text;
  if (pid < 0 || nohang)
    pid = (pid_t)strtol(text, &end, 10);
  if (!pid) /* they all still run */
    return 0;
  if (status)
    *status = encode(end);
  return pid;
}

pid_t wait(int *status) { return waitpid(-1, status, 0); }

pid_t wait4(pid_t pid, int *status, int options, struct rusage *usage) {
  pid = waitpid(pid, status, options);
  if (pid > 0 && usage)
    memset(usage, 0, sizeof *usage);
  return pid;
}

pid_t wait3(int *status, int options, struct rusage *usage) {
  return wait4(-1, status, options, usage);
}
