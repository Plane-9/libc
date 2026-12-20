#include <libgen.h>
#include <string.h>

char *basename(char *path) {
  if (!path || !*path)
    return ".";
  size_t i = strlen(path) - 1;
  while (i && path[i] == '/')
    path[i--] = '\0';
  while (i && path[i - 1] != '/')
    i--;
  return path + i;
}

char *dirname(char *path) {
  if (!path || !*path)
    return ".";
  size_t i = strlen(path) - 1;
  while (i && path[i] == '/') /* trailing slashes */
    i--;
  while (i && path[i] != '/') /* the last component */
    i--;
  if (!i && path[0] != '/')
    return ".";
  while (i && path[i - 1] == '/') /* the slashes before it */
    i--;
  if (i && path[i] == '/')
    i--;
  path[i + 1] = '\0';
  return path;
}
