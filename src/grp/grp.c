#include "internal/path.h"
#include <dirent.h>
#include <errno.h>
#include <grp.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define GROUPS "/etc/adm/groups/"

static int load(const char *name, struct group *grp, char *buf, size_t len) {
  if (!*name || *name == '.' || strchr(name, '/'))
    return ENOENT;
  if (strlen(GROUPS) + strlen(name) + 4 > __PATH_MAX)
    return ENAMETOOLONG;

  char path[__PATH_MAX], id[24];
  strcpy(path, GROUPS);
  strcat(path, name);
  strcat(path, "/id");
  long n = __read_text(path, id, sizeof id);
  if (n < 0)
    return errno;
  if (n && id[n - 1] == '\n')
    id[--n] = '\0';
  else if ((size_t)n == sizeof id - 1)
    return ERANGE;

  size_t used = strlen(name) + 1 + 2;
  size_t pad = (-((uintptr_t)buf + used)) % sizeof(char *);
  if (used + pad + sizeof(char *) > len)
    return ERANGE;
  grp->gr_name = memcpy(buf, name, strlen(name) + 1);
  grp->gr_passwd = strcpy(buf + strlen(name) + 1, "x");
  grp->gr_mem = (char **)(buf + used + pad);
  grp->gr_mem[0] = NULL;
  grp->gr_gid = (gid_t)strtoul(id, NULL, 10);
  return 0;
}

static int finish(int e, struct group *grp, struct group **result) {
  *result = e ? NULL : grp;
  return e == ENOENT ? 0 : e;
}

int getgrnam_r(const char *name, struct group *grp, char *buf, size_t len,
               struct group **result) {
  int saved = errno;
  int e = load(name, grp, buf, len);
  errno = saved;
  return finish(e, grp, result);
}

int getgrgid_r(gid_t gid, struct group *grp, char *buf, size_t len,
               struct group **result) {
  int saved = errno;
  int e = ENOENT;
  DIR *groups = opendir(GROUPS);
  if (!groups) {
    e = errno;
  } else {
    for (struct dirent *d; (d = readdir(groups));) {
      if (d->d_name[0] == '.')
        continue;
      struct group *r;
      int le = getgrnam_r(d->d_name, grp, buf, len, &r);
      if (le || (r && r->gr_gid == gid)) {
        e = le;
        break;
      }
    }
    closedir(groups);
  }
  errno = saved;
  return finish(e, grp, result);
}

static struct group entry;
static char strings[__PATH_MAX];

static struct group *report(int e, struct group *result) {
  if (e)
    errno = e;
  return result;
}

struct group *getgrnam(const char *name) {
  struct group *result;
  int e = getgrnam_r(name, &entry, strings, sizeof strings, &result);
  return report(e, result);
}

struct group *getgrgid(gid_t gid) {
  struct group *result;
  int e = getgrgid_r(gid, &entry, strings, sizeof strings, &result);
  return report(e, result);
}

static DIR *walk;

void endgrent(void) {
  if (walk)
    closedir(walk);
  walk = NULL;
}

void setgrent(void) { endgrent(); }

struct group *getgrent(void) {
  if (!walk && !(walk = opendir(GROUPS)))
    return NULL;
  for (struct dirent *d; (d = readdir(walk));) {
    struct group *result;
    int e = getgrnam_r(d->d_name, &entry, strings, sizeof strings, &result);
    if (e || result)
      return report(e, result);
  }
  return NULL;
}
