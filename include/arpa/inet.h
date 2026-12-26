#pragma once

#include <netinet/in.h>

int inet_aton(const char *text, struct in_addr *addr);
in_addr_t inet_addr(const char *text);
char *inet_ntoa(struct in_addr addr);
/* Only AF_INET is supported. */
int inet_pton(int family, const char *restrict text, void *restrict addr);
const char *inet_ntop(int family, const void *restrict addr,
                      char *restrict text, socklen_t len);
