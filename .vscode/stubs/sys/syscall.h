#pragma once

#ifndef CPP_TCP_STUB_SYS_SYSCALL_H
#define CPP_TCP_STUB_SYS_SYSCALL_H

#ifdef __cplusplus
extern "C"
{
#endif

    // Функция syscall — объявление (реализация нам для IntelliSense не нужна)
    long syscall(long number, ...);

// Часто используемые номера системных вызовов (Linux x86_64).
// Если у вас ARM — значения будут другими, но для IntelliSense это не важно:
// главное, чтобы имена существовали.
#ifndef SYS_read
#define SYS_read 0
#endif
#ifndef SYS_write
#define SYS_write 1
#endif
#ifndef SYS_open
#define SYS_open 2
#endif
#ifndef SYS_close
#define SYS_close 3
#endif
#ifndef SYS_mmap
#define SYS_mmap 9
#endif
#ifndef SYS_getpid
#define SYS_getpid 39
#endif
#ifndef SYS_socket
#define SYS_socket 41
#endif
#ifndef SYS_connect
#define SYS_connect 42
#endif
#ifndef SYS_accept
#define SYS_accept 43
#endif
#ifndef SYS_sendto
#define SYS_sendto 44
#endif
#ifndef SYS_recvfrom
#define SYS_recvfrom 45
#endif
#ifndef SYS_bind
#define SYS_bind 49
#endif
#ifndef SYS_listen
#define SYS_listen 50
#endif
#ifndef SYS_fcntl
#define SYS_fcntl 72
#endif
#ifndef SYS_gettid
#define SYS_gettid 186
#endif
#ifndef SYS_epoll_create
#define SYS_epoll_create 213
#endif
#ifndef SYS_epoll_wait
#define SYS_epoll_wait 232
#endif
#ifndef SYS_epoll_ctl
#define SYS_epoll_ctl 233
#endif
#ifndef SYS_tgkill
#define SYS_tgkill 234
#endif
#ifndef SYS_eventfd
#define SYS_eventfd 284
#endif
#ifndef SYS_accept4
#define SYS_accept4 288
#endif
#ifndef SYS_eventfd2
#define SYS_eventfd2 290
#endif
#ifndef SYS_epoll_create1
#define SYS_epoll_create1 291
#endif

// Иногда нужен SYS_getrandom (Linux >= 3.17)
#ifndef SYS_getrandom
#define SYS_getrandom 318
#endif

#ifdef __cplusplus
}
#endif

#endif // CPP_TCP_STUB_SYS_SYSCALL_H