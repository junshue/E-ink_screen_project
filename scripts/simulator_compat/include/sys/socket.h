// Minimal POSIX-socket shim for the Windows simulator host build.
//
// The simulator's network shims call the POSIX socket API, but pulling in
// <winsock2.h>/<windows.h> defines Win32 macros (TRANSPARENT, IGNORE, LIGHT,
// ...) that collide with firmware identifiers in headers included later.
// Networking is not part of the Windows simulator milestone, so this header
// provides compile-time compatible POSIX declarations with harmless stubs:
// socket()/bind()/listen()/accept()/select() report failure and the firmware
// falls back to its "no network" paths. Real networking stays on Linux/macOS
// (or a future Winsock port with proper WSAStartup/SOCKET handling).
#pragma once

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#ifndef _TIMEVAL_DEFINED
#define _TIMEVAL_DEFINED
struct timeval {
  long tv_sec;
  long tv_usec;
};
#endif

#ifndef AF_UNSPEC
#define AF_UNSPEC 0
#endif
#ifndef AF_INET
#define AF_INET 2
#endif
#ifndef AF_INET6
#define AF_INET6 23
#endif

#ifndef SOCK_STREAM
#define SOCK_STREAM 1
#endif
#ifndef SOCK_DGRAM
#define SOCK_DGRAM 2
#endif

#ifndef IPPROTO_TCP
#define IPPROTO_TCP 6
#endif
#ifndef IPPROTO_UDP
#define IPPROTO_UDP 17
#endif

#ifndef SOL_SOCKET
#define SOL_SOCKET 0xffff
#endif
#ifndef SO_REUSEADDR
#define SO_REUSEADDR 0x0004
#endif
#ifndef SO_SNDTIMEO
#define SO_SNDTIMEO 0x1005
#endif
#ifndef SO_RCVTIMEO
#define SO_RCVTIMEO 0x1006
#endif

#ifndef MSG_DONTWAIT
#define MSG_DONTWAIT 0x40
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0x4000
#endif
#ifndef SHUT_RDWR
#define SHUT_RDWR 2
#endif

#ifndef INADDR_ANY
#define INADDR_ANY ((uint32_t)0x00000000)
#endif
#ifndef INADDR_LOOPBACK
#define INADDR_LOOPBACK ((uint32_t)0x7f000001)
#endif

// fcntl() flags used only for non-blocking sockets in the discovery path.
#ifndef F_GETFL
#define F_GETFL 3
#endif
#ifndef F_SETFL
#define F_SETFL 4
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0x4000
#endif

typedef unsigned int socklen_t;

struct in_addr {
  uint32_t s_addr;
};

struct sockaddr {
  unsigned short sa_family;
  char sa_data[14];
};

struct sockaddr_in {
  short sin_family;
  unsigned short sin_port;
  struct in_addr sin_addr;
  char sin_zero[8];
};

struct sockaddr_storage {
  unsigned short ss_family;
  char __ss_pad[126];
};

struct addrinfo {
  int ai_flags;
  int ai_family;
  int ai_socktype;
  int ai_protocol;
  socklen_t ai_addrlen;
  struct sockaddr *ai_addr;
  char *ai_canonname;
  struct addrinfo *ai_next;
};

#ifndef FD_SETSIZE
#define FD_SETSIZE 64
#endif
typedef struct fd_set {
  unsigned int fd_count;
  int fd_array[FD_SETSIZE];
} fd_set;

#define FD_ZERO(set) ((set)->fd_count = 0)
#define FD_SET(fd, set)                                 \
  do {                                                  \
    if ((set)->fd_count < (unsigned int)FD_SETSIZE)     \
      (set)->fd_array[(set)->fd_count++] = (fd);        \
  } while (0)
#define FD_CLR(fd, set)                                 \
  do {                                                  \
    for (unsigned int __i = 0; __i < (set)->fd_count; ++__i) { \
      if ((set)->fd_array[__i] == (fd)) {               \
        (set)->fd_array[__i] = (set)->fd_array[--(set)->fd_count]; \
        break;                                          \
      }                                                 \
    }                                                   \
  } while (0)
#ifdef __cplusplus
#define FD_ISSET(fd, set)                               \
  ([](const fd_set *__s, int __fd) {                    \
    for (unsigned int __i = 0; __i < __s->fd_count; ++__i) \
      if (__s->fd_array[__i] == __fd) return true;      \
    return false;                                       \
  }((set), (fd)))
#else
static inline int sim_fd_isset(const fd_set *s, int fd) {
  for (unsigned int i = 0; i < s->fd_count; ++i)
    if (s->fd_array[i] == fd) return 1;
  return 0;
}
#define FD_ISSET(fd, set) sim_fd_isset((set), (fd))
#endif

#ifdef __cplusplus
extern "C" {
#endif

static inline int socket(int domain, int type, int protocol) {
  (void)domain; (void)type; (void)protocol;
  errno = EAFNOSUPPORT;
  return -1;
}
static inline int bind(int fd, const struct sockaddr *addr, socklen_t len) {
  (void)fd; (void)addr; (void)len;
  errno = ENOTSOCK;
  return -1;
}
static inline int listen(int fd, int backlog) {
  (void)fd; (void)backlog;
  errno = ENOTSOCK;
  return -1;
}
static inline int accept(int fd, struct sockaddr *addr, socklen_t *len) {
  (void)fd; (void)addr; (void)len;
  errno = ENOTSOCK;
  return -1;
}
static inline int connect(int fd, const struct sockaddr *addr, socklen_t len) {
  (void)fd; (void)addr; (void)len;
  errno = ENOTSOCK;
  return -1;
}
static inline ssize_t send(int fd, const void *buf, size_t len, int flags) {
  (void)fd; (void)buf; (void)len; (void)flags;
  errno = ENOTSOCK;
  return -1;
}
static inline ssize_t recv(int fd, void *buf, size_t len, int flags) {
  (void)fd; (void)buf; (void)len; (void)flags;
  errno = ENOTSOCK;
  return -1;
}
static inline ssize_t sendto(int fd, const void *buf, size_t len, int flags,
                             const struct sockaddr *addr, socklen_t addrlen) {
  (void)fd; (void)buf; (void)len; (void)flags; (void)addr; (void)addrlen;
  errno = ENOTSOCK;
  return -1;
}
static inline ssize_t recvfrom(int fd, void *buf, size_t len, int flags,
                               struct sockaddr *addr, socklen_t *addrlen) {
  (void)fd; (void)buf; (void)len; (void)flags; (void)addr; (void)addrlen;
  errno = ENOTSOCK;
  return -1;
}
static inline int setsockopt(int fd, int level, int optname, const void *optval,
                             socklen_t optlen) {
  (void)fd; (void)level; (void)optname; (void)optval; (void)optlen;
  errno = ENOTSOCK;
  return -1;
}
static inline int getsockopt(int fd, int level, int optname, void *optval,
                             socklen_t *optlen) {
  (void)fd; (void)level; (void)optname; (void)optval; (void)optlen;
  errno = ENOTSOCK;
  return -1;
}
static inline int shutdown(int fd, int how) {
  (void)fd; (void)how;
  errno = ENOTSOCK;
  return -1;
}
static inline int select(int nfds, fd_set *readfds, fd_set *writefds,
                         fd_set *exceptfds, struct timeval *timeout) {
  (void)nfds; (void)readfds; (void)writefds; (void)exceptfds; (void)timeout;
  errno = EBADF;
  return -1;
}
static inline int fcntl(int fd, int cmd, ...) {
  (void)fd; (void)cmd;
  errno = EBADF;
  return -1;
}
static inline int getaddrinfo(const char *node, const char *service,
                              const struct addrinfo *hints,
                              struct addrinfo **res) {
  (void)node; (void)service; (void)hints;
  if (res) *res = NULL;
  return -1;
}
static inline void freeaddrinfo(struct addrinfo *res) { (void)res; }

static inline uint16_t htons(uint16_t v) { return (uint16_t)((v << 8) | (v >> 8)); }
static inline uint16_t ntohs(uint16_t v) { return htons(v); }
static inline uint32_t htonl(uint32_t v) {
  return ((v & 0x000000ffu) << 24) | ((v & 0x0000ff00u) << 8) |
         ((v & 0x00ff0000u) >> 8) | ((v & 0xff000000u) >> 24);
}
static inline uint32_t ntohl(uint32_t v) { return htonl(v); }
static inline int inet_pton(int af, const char *src, void *dst) {
  (void)af; (void)src; (void)dst;
  return 0;
}
static inline const char *inet_ntop(int af, const void *src, char *dst, socklen_t size) {
  (void)af; (void)src;
  if (dst && size) dst[0] = '\0';
  return NULL;
}
static inline char *inet_ntoa(struct in_addr in) {
  static char buf[16];
  buf[0] = '\0';
  (void)in;
  return buf;
}

#ifdef __cplusplus
}
#endif
