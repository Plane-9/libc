#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char chars[] =
    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

int mkstemp(char *tmpl) {
  size_t len = strlen(tmpl);
  if (len < 6 || memcmp(tmpl + len - 6, "XXXXXX", 6) != 0) {
    errno = EINVAL;
    return -1;
  }

  int saved = errno;
  int random = open("/dev/random", O_RDONLY);
  if (random < 0)
    return -1;

  int result = -1;
  for (int attempt = 0; attempt < 100; attempt++) {
    unsigned char bytes[6];
    if (read(random, bytes, sizeof bytes) != (ssize_t)sizeof bytes) {
      errno = EIO;
      break;
    }
    for (int i = 0; i < 6; i++)
      tmpl[len - 6 + i] = chars[bytes[i] % (sizeof chars - 1)];

    result = open(tmpl, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (result >= 0) {
      errno = saved;
      break;
    }
    if (errno != EEXIST)
      break;
  }

  int err = errno;
  close(random);
  errno = err;
  return result;
}
