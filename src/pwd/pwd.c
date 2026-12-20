/* The user database, served by the adm file system on /etc/adm:
 * users/<name>/{id,group,home,shell} and groups/<name>/id. */
#include "internal/path.h"
#include <dirent.h>
#include <errno.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>

#define USERS "/etc/adm/users/"
#define GROUPS "/etc/adm/groups/"

/* Reads <root><name>/<file> without its newline. Returns 0 or an error. */
static int field(const char *root, const char *name, const char *file,
                 char *out, size_t cap) {
  char path[__PATH_MAX];
  if (strlen(root) + strlen(name) + strlen(file) + 2 > sizeof path)
    return ENAMETOOLONG;
  strcpy(path, root);
  strcat(path, name);
  strcat(path, "/");
  strcat(path, file);

  long n = __read_text(path, out, cap);
  if (n < 0)
    return errno;
  if (n && out[n - 1] == '\n')
    out[--n] = '\0';
  else if ((size_t)n == cap - 1)
    return ERANGE;
  return 0;
}

/* Fills `pwd` for the user `name`, its strings in `buf`. */
static int load(const char *name, struct passwd *pwd, char *buf, size_t len) {
  if (!*name || *name == '.' || strchr(name, '/'))
    return ENOENT;

  size_t used = strlen(name) + 1;
  if (used + 3 > len)
    return ERANGE;
  pwd->pw_name = memcpy(buf, name, used);
  pwd->pw_passwd = strcpy(buf + used, "x");
  pwd->pw_gecos = buf + used + 1;
  used += 2;

  char id[24], group[__NAME_MAX + 2];
  int e = field(USERS, name, "id", id, sizeof id);
  if (e)
    return e;
  pwd->pw_uid = (uid_t)strtoul(id, NULL, 10);
  if ((e = field(USERS, name, "group", group, sizeof group)))
    return e;
  if ((e = field(GROUPS, group, "id", id, sizeof id)))
    return e;
  pwd->pw_gid = (gid_t)strtoul(id, NULL, 10);

  char **strings[] = {&pwd->pw_dir, &pwd->pw_shell};
  const char *files[] = {"home", "shell"};
  for (int i = 0; i < 2; i++) {
    if (len - used < 2)
      return ERANGE;
    if ((e = field(USERS, name, files[i], buf + used, len - used)))
      return e;
    *strings[i] = buf + used;
    used += strlen(buf + used) + 1;
  }
  return 0;
}

/* A user that does not exist is no error, only a null result. */
static int finish(int e, struct passwd *pwd, struct passwd **result) {
  *result = e ? NULL : pwd;
  return e == ENOENT ? 0 : e;
}

int getpwnam_r(const char *name, struct passwd *pwd, char *buf, size_t len,
               struct passwd **result) {
  int saved = errno;
  int e = load(name, pwd, buf, len);
  errno = saved;
  return finish(e, pwd, result);
}

int getpwuid_r(uid_t uid, struct passwd *pwd, char *buf, size_t len,
               struct passwd **result) {
  int saved = errno;
  int e = ENOENT;
  DIR *users = opendir(USERS);
  if (!users) {
    e = errno;
  } else {
    for (struct dirent *d; (d = readdir(users));) {
      char id[24];
      if (d->d_name[0] != '.' &&
          !field(USERS, d->d_name, "id", id, sizeof id) &&
          (uid_t)strtoul(id, NULL, 10) == uid) {
        e = load(d->d_name, pwd, buf, len);
        break;
      }
    }
    closedir(users);
  }
  errno = saved;
  return finish(e, pwd, result);
}

/* The results of the functions without _r. */
static struct passwd entry;
static char strings[2 * __PATH_MAX];

static struct passwd *report(int e, struct passwd *result) {
  if (e)
    errno = e;
  return result;
}

struct passwd *getpwnam(const char *name) {
  struct passwd *result;
  int e = getpwnam_r(name, &entry, strings, sizeof strings, &result);
  return report(e, result);
}

struct passwd *getpwuid(uid_t uid) {
  struct passwd *result;
  int e = getpwuid_r(uid, &entry, strings, sizeof strings, &result);
  return report(e, result);
}

static DIR *walk;

void endpwent(void) {
  if (walk)
    closedir(walk);
  walk = NULL;
}

void setpwent(void) { endpwent(); }

struct passwd *getpwent(void) {
  if (!walk && !(walk = opendir(USERS)))
    return NULL;
  for (struct dirent *d; (d = readdir(walk));) {
    struct passwd *result;
    int e = getpwnam_r(d->d_name, &entry, strings, sizeof strings, &result);
    if (e || result)
      return report(e, result);
  }
  return NULL;
}
