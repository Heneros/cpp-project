#pragma once

#ifndef CPP_TCP_STUB_SYS_EPOLL_H
#define CPP_TCP_STUB_SYS_EPOLL_H

#include <cstdint>

#ifdef __cplusplus
extern "C"
{
#endif

#ifndef EPOLLIN
#define EPOLLIN 0x001
#endif

#ifndef EPOLLOUT
#define EPOLLOUT 0x004
#endif

#ifndef EPOLLERR
#define EPOLLERR 0x008
#endif

#ifndef EPOLLHUP
#define EPOLLHUP 0x010
#endif

#ifndef EPOLLRDHUP
#define EPOLLRDHUP 0x2000
#endif

#ifndef EPOLLET
#define EPOLLET (1u << 31)
#endif

#ifndef EPOLLONESHOT
#define EPOLLONESHOT (1u << 30)
#endif

#ifndef EPOLL_CTL_ADD
#define EPOLL_CTL_ADD 1
#endif

#ifndef EPOLL_CTL_DEL
#define EPOLL_CTL_DEL 2
#endif

#ifndef EPOLL_CTL_MOD
#define EPOLL_CTL_MOD 3
#endif

#ifndef EPOLL_CLOEXEC
#define EPOLL_CLOEXEC 02000000
#endif

    typedef union epoll_data
    {
        void *ptr;
        int fd;
        uint32_t u32;
        uint64_t u64;
    } epoll_data_t;

    struct epoll_event
    {
        uint32_t events;
        epoll_data_t data;
    };

    int epoll_create1(int flags);

    int epoll_ctl(int epfd,
                  int op,
                  int fd,
                  struct epoll_event *event);

    int epoll_wait(int epfd,
                   struct epoll_event *events,
                   int maxevents,
                   int timeout);

#ifdef __cplusplus
}
#endif

#endif // CPP_TCP_STUB_SYS_EPOLL_H