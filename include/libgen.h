#pragma once

/* Both may modify `path`, and return a pointer into it or to a constant. */
char *basename(char *path);
char *dirname(char *path);
