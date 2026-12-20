#include "internal/path.h"
#include <errno.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define CONSCTL "/dev/consctl"

static int check_tty(int fd) { return isatty(fd) ? 0 : -1; }

static const struct {
  const char *name;
  tcflag_t flag;
  int input;
} switches[] = {
    {"echo", ECHO, 0},
    {"raw", ICANON, 0}, /* raw is ICANON off */
    {"sig", ISIG, 0},
    {"crnl", ICRNL, 1},
};
#define SWITCHES (sizeof switches / sizeof *switches)

/* What was last set, so the settings the console has no use for read back. */
static struct termios kept;
static int have_kept;

static int write_switch(const char *name, int on) {
  char cmd[16];
  strcat(strcat(strcpy(cmd, name), " "), on ? "on" : "off");

  int64_t fd = __open(CONSCTL, __OPEN_FLAG_WRITE);
  if (fd < 0)
    return -1;
  int64_t r = __write((uint32_t)fd, cmd, strlen(cmd), __CURRENT_OFFSET);
  int saved = errno;
  __close((uint32_t)fd);
  errno = saved;
  return r < 0 ? -1 : 0;
}

static void defaults(struct termios *t) {
  memset(t, 0, sizeof *t);
  t->c_iflag = ICRNL;
  t->c_oflag = OPOST | ONLCR;
  t->c_cflag = CS8 | CREAD;
  t->c_lflag = ISIG | ICANON | IEXTEN | ECHO | ECHOE | ECHOK;
  t->c_cc[VINTR] = 3;
  t->c_cc[VEOF] = 4;
  t->c_cc[VERASE] = 127;
  t->c_cc[VMIN] = 1;
  t->c_ispeed = t->c_ospeed = B38400;
}

int tcgetattr(int fd, struct termios *t) {
  char state[256];
  if (check_tty(fd) < 0 || __read_text(CONSCTL, state, sizeof state) < 0)
    return -1;

  if (have_kept)
    *t = kept;
  else
    defaults(t);

  for (size_t i = 0; i < SWITCHES; i++) {
    char line[16];
    strcat(strcpy(line, switches[i].name), " on\n");
    int on = strstr(state, line) != NULL;
    if (switches[i].flag == ICANON && !switches[i].input)
      on = !on;
    tcflag_t *flags = switches[i].input ? &t->c_iflag : &t->c_lflag;
    *flags = on ? *flags | switches[i].flag : *flags & ~switches[i].flag;
  }
  return 0;
}

int tcsetattr(int fd, int actions, const struct termios *t) {
  if (actions < TCSANOW || actions > TCSAFLUSH) {
    errno = EINVAL;
    return -1;
  }
  struct termios now;
  if (tcgetattr(fd, &now) < 0)
    return -1;

  for (size_t i = 0; i < SWITCHES; i++) {
    tcflag_t want = switches[i].input ? t->c_iflag : t->c_lflag;
    tcflag_t have = switches[i].input ? now.c_iflag : now.c_lflag;
    if (!((want ^ have) & switches[i].flag))
      continue;
    int on = (want & switches[i].flag) != 0;
    if (switches[i].flag == ICANON && !switches[i].input)
      on = !on;
    if (write_switch(switches[i].name, on) < 0)
      return -1;
  }
  kept = *t;
  have_kept = 1;
  return 0;
}

void cfmakeraw(struct termios *t) {
  t->c_iflag &=
      ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
  t->c_oflag &= ~OPOST;
  t->c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
  t->c_cflag = (t->c_cflag & ~(CSIZE | PARENB)) | CS8;
  t->c_cc[VMIN] = 1;
  t->c_cc[VTIME] = 0;
}

/* Console writes are synchronous. */
int tcdrain(int fd) { return check_tty(fd); }

int tcflush(int fd, int queue) {
  if (check_tty(fd) < 0)
    return -1;
  if (queue == TCOFLUSH) /* nothing is ever queued */
    return 0;
  errno = queue == TCIFLUSH || queue == TCIOFLUSH ? ENOSYS : EINVAL;
  return -1;
}

int tcflow(int fd, int action) {
  (void)action;
  if (check_tty(fd) == 0)
    errno = ENOSYS;
  return -1;
}

int tcsendbreak(int fd, int duration) {
  (void)duration;
  return check_tty(fd);
}

speed_t cfgetispeed(const struct termios *t) { return t->c_ispeed; }
speed_t cfgetospeed(const struct termios *t) { return t->c_ospeed; }

int cfsetispeed(struct termios *t, speed_t speed) {
  t->c_ispeed = speed;
  return 0;
}

int cfsetospeed(struct termios *t, speed_t speed) {
  t->c_ospeed = speed;
  return 0;
}
