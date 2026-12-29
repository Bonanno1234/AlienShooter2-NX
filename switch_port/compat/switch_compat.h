#pragma once
#ifdef __SWITCH__
#include <switch.h>
#include <pthread.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>

#ifndef pthread_setname_np
#define pthread_setname_np(thread, name) ((void)0)
#endif

#ifndef SO_RCVTIMEO
#define SO_RCVTIMEO 0x1006
#endif

#ifndef CLOCK_THREAD_CPUTIME_ID
#define CLOCK_THREAD_CPUTIME_ID CLOCK_MONOTONIC
#endif

#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef ESHUTDOWN
#define ESHUTDOWN 10801
#endif
#ifndef INET_ADDRSTRLEN
#define INET_ADDRSTRLEN 16
#endif
#ifndef IFF_UP
#define IFF_UP 0x1
#endif
#ifndef IFF_BROADCAST
#define IFF_BROADCAST 0x2
#endif
#ifndef IFF_LOOPBACK
#define IFF_LOOPBACK 0x8
#endif
#ifndef IFF_POINTOPOINT
#define IFF_POINTOPOINT 0x10
#endif
#ifndef IFF_MULTICAST
#define IFF_MULTICAST 0x1000
#endif
#ifndef INADDR_LOOPBACK
#define INADDR_LOOPBACK ((uint32_t)0x7f000001u)
#endif
#ifndef SOCK_NONBLOCK
#define SOCK_NONBLOCK 0
#endif
#ifndef SOCK_CLOEXEC
#define SOCK_CLOEXEC 0
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#ifndef IP_TTL
#define IP_TTL 2
#endif
#ifdef __cplusplus
#include <unistd.h>
static inline int ftruncate(int, off_t) { return -1; }
static inline int accept4(int s, struct sockaddr* a, socklen_t* l, int) { return accept(s, a, l); }
static inline ssize_t pread(int fd, void* buf, size_t count, off_t offset) {
    off_t cur = lseek(fd, 0, SEEK_CUR);
    if (cur < 0 || lseek(fd, offset, SEEK_SET) < 0) return -1;
    ssize_t r = read(fd, buf, count);
    lseek(fd, cur, SEEK_SET);
    return r;
}
static inline void sync(void) {}
#endif

#ifndef MAP_FAILED
#define MAP_FAILED ((void*)-1)
#endif
#ifndef PROT_NONE
#define PROT_NONE  0
#define PROT_READ  1
#define PROT_WRITE 2
#endif
#ifdef __cplusplus
extern "C" {
    bool switchEglMakeCurrent(void);
    void switchEglReleaseCurrent(void);
    void switchEglSwapBuffers(void);
    void switchEglGetSize(int* w, int* h);
}
#endif
#endif
