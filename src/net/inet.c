#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint16_t htons(uint16_t n) { return __builtin_bswap16(n); }
uint16_t ntohs(uint16_t n) { return __builtin_bswap16(n); }
uint32_t htonl(uint32_t n) { return __builtin_bswap32(n); }
uint32_t ntohl(uint32_t n) { return __builtin_bswap32(n); }

/* Takes one to four parts, of which the last fills the remaining bytes. */
int inet_aton(const char *text, struct in_addr *addr) {
  uint32_t value = 0;
  for (int i = 0; i < 4; i++) {
    if (*text < '0' || *text > '9')
      return 0;
    char *end;
    unsigned long part = strtoul(text, &end, 0);
    if (*end == '.' && i < 3) {
      if (part > 255)
        return 0;
      value |= (uint32_t)part << (24 - 8 * i);
      text = end + 1;
      continue;
    }
    if (*end && !strchr(" \t\n\r\f\v", *end))
      return 0;
    if (part > 0xffffffffUL >> (8 * i))
      return 0;
    addr->s_addr = htonl(value | (uint32_t)part);
    return 1;
  }
  return 0;
}

in_addr_t inet_addr(const char *text) {
  struct in_addr addr;
  return inet_aton(text, &addr) ? addr.s_addr : INADDR_NONE;
}

char *inet_ntoa(struct in_addr addr) {
  static char text[INET_ADDRSTRLEN];
  return (char *)inet_ntop(AF_INET, &addr, text, sizeof text);
}

/* Unlike inet_aton, takes exactly four decimal parts. */
int inet_pton(int family, const char *restrict text, void *restrict addr) {
  if (family != AF_INET) {
    errno = EAFNOSUPPORT;
    return -1;
  }
  uint8_t bytes[4];
  for (int i = 0; i < 4; i++) {
    unsigned value = 0;
    int digits = 0;
    while (*text >= '0' && *text <= '9') {
      if (++digits > 3 || (digits > 1 && !value))
        return 0;
      value = value * 10 + (unsigned)(*text++ - '0');
    }
    if (!digits || value > 255 || *text != (i < 3 ? '.' : '\0'))
      return 0;
    text += i < 3;
    bytes[i] = (uint8_t)value;
  }
  memcpy(addr, bytes, sizeof bytes);
  return 1;
}

const char *inet_ntop(int family, const void *restrict addr,
                      char *restrict text, socklen_t len) {
  if (family != AF_INET) {
    errno = EAFNOSUPPORT;
    return NULL;
  }
  const uint8_t *b = addr;
  char full[INET_ADDRSTRLEN];
  int n = snprintf(full, sizeof full, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
  if ((socklen_t)n >= len) {
    errno = ENOSPC;
    return NULL;
  }
  return memcpy(text, full, (size_t)n + 1);
}
