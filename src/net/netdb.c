#include "internal/path.h"
#include "internal/socket.h"
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_NAME 253
/* netd gives at most 8 addresses, one per line. */
#define MAX_ADDRESSES 8

struct entry {
  struct addrinfo info;
  struct sockaddr_in addr;
};

/* Returns the number of addresses, or an EAI_* error. */
static int look_up(const char *host, struct in_addr found[MAX_ADDRESSES]) {
  if (!*host || strlen(host) > MAX_NAME || strchr(host, '/'))
    return EAI_NONAME;
  char path[sizeof __NETD "/dns/" + MAX_NAME] = __NETD "/dns/";
  strcat(path, host);
  char text[MAX_ADDRESSES * INET_ADDRSTRLEN + 1];
  if (__read_text(path, text, sizeof text) < 0) {
    if (errno == EIO)
      return EAI_AGAIN;
    if (errno != ENOENT && errno != EINVAL)
      return EAI_SYSTEM;
    if (access(__NETD "/dns", F_OK) == 0)
      return EAI_NONAME;
    errno = ENETDOWN; /* netd is not running */
    return EAI_SYSTEM;
  }
  int count = 0;
  for (char *line = text; *line && count < MAX_ADDRESSES;) {
    char *end = line + strcspn(line, "\n");
    char *next = *end ? end + 1 : end;
    *end = '\0';
    count += inet_pton(AF_INET, line, &found[count]) == 1;
    line = next;
  }
  return count ? count : EAI_NONAME;
}

static int parse_port(const char *service, in_port_t *port) {
  char *end;
  unsigned long n = strtoul(service, &end, 10);
  if (*service < '0' || *service > '9' || *end || n > 65535)
    return 0;
  *port = htons((uint16_t)n);
  return 1;
}

int getaddrinfo(const char *restrict host, const char *restrict service,
                const struct addrinfo *restrict hints,
                struct addrinfo **restrict result) {
  static const struct addrinfo none;
  if (!hints)
    hints = &none;
  int flags = hints->ai_flags, type = hints->ai_socktype;
  int protocol = hints->ai_protocol;
  if (flags & ~(AI_PASSIVE | AI_CANONNAME | AI_NUMERICHOST | AI_V4MAPPED |
                AI_ALL | AI_ADDRCONFIG | AI_NUMERICSERV) ||
      (flags & AI_CANONNAME && !host))
    return EAI_BADFLAGS;
  if (!host && !service)
    return EAI_NONAME;
  if (hints->ai_family != AF_UNSPEC && hints->ai_family != AF_INET)
    return EAI_FAMILY;

  static const struct {
    int type, protocol;
  } kinds[] = {{SOCK_STREAM, IPPROTO_TCP}, {SOCK_DGRAM, IPPROTO_UDP}};
  int matches = 0;
  for (int k = 0; k < 2; k++)
    matches += (!type || type == kinds[k].type) &&
               (!protocol || protocol == kinds[k].protocol);
  if (!matches)
    return EAI_SOCKTYPE;

  in_port_t port = 0;
  if (service && !parse_port(service, &port))
    return flags & AI_NUMERICSERV ? EAI_NONAME : EAI_SERVICE;

  struct in_addr found[MAX_ADDRESSES];
  int count = 1;
  if (!host) {
    found[0].s_addr = htonl(flags & AI_PASSIVE ? INADDR_ANY : INADDR_LOOPBACK);
  } else if (!inet_aton(host, &found[0])) {
    if (flags & AI_NUMERICHOST)
      return EAI_NONAME;
    count = look_up(host, found);
    if (count < 0)
      return count;
  }

  struct addrinfo *list = NULL, **tail = &list;
  for (int i = 0; i < count; i++)
    for (int k = 0; k < 2; k++) {
      if ((type && type != kinds[k].type) ||
          (protocol && protocol != kinds[k].protocol))
        continue;
      struct entry *e = calloc(1, sizeof *e);
      if (!e) {
        freeaddrinfo(list);
        return EAI_MEMORY;
      }
      e->addr.sin_family = AF_INET;
      e->addr.sin_port = port;
      e->addr.sin_addr = found[i];
      e->info.ai_flags = flags;
      e->info.ai_family = AF_INET;
      e->info.ai_socktype = kinds[k].type;
      e->info.ai_protocol = kinds[k].protocol;
      e->info.ai_addrlen = sizeof e->addr;
      e->info.ai_addr = (struct sockaddr *)&e->addr;
      *tail = &e->info;
      tail = &e->info.ai_next;
    }
  if (flags & AI_CANONNAME && !(list->ai_canonname = strdup(host))) {
    freeaddrinfo(list);
    return EAI_MEMORY;
  }
  *result = list;
  return 0;
}

void freeaddrinfo(struct addrinfo *list) {
  while (list) {
    struct addrinfo *next = list->ai_next;
    free(list->ai_canonname);
    free(list); /* the first member of its entry */
    list = next;
  }
}

int getnameinfo(const struct sockaddr *restrict addr, socklen_t len,
                char *restrict host, socklen_t host_len, char *restrict service,
                socklen_t service_len, int flags) {
  if (addr->sa_family != AF_INET || len < sizeof(struct sockaddr_in))
    return EAI_FAMILY;
  const struct sockaddr_in *in = (const struct sockaddr_in *)addr;
  if (host && host_len) {
    if (flags & NI_NAMEREQD)
      return EAI_NONAME;
    if (!inet_ntop(AF_INET, &in->sin_addr, host, host_len))
      return EAI_OVERFLOW;
  }
  if (service && service_len &&
      (socklen_t)snprintf(service, service_len, "%u", ntohs(in->sin_port)) >=
          service_len)
    return EAI_OVERFLOW;
  return 0;
}

const char *gai_strerror(int error) {
  switch (error) {
  case 0:
    return "Success";
  case EAI_BADFLAGS:
    return "Invalid flags";
  case EAI_NONAME:
    return "Name or service not known";
  case EAI_AGAIN:
    return "Temporary failure in name resolution";
  case EAI_FAIL:
    return "Name resolution failed";
  case EAI_FAMILY:
    return "Address family not supported";
  case EAI_SOCKTYPE:
    return "Socket type not supported";
  case EAI_SERVICE:
    return "Service not known";
  case EAI_MEMORY:
    return "Out of memory";
  case EAI_SYSTEM:
    return "System error";
  case EAI_OVERFLOW:
    return "Result too large";
  default:
    return "Unknown error";
  }
}
