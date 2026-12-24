#pragma once

#ifndef CPP_TCP_STUB_NETDB_H
#define CPP_TCP_STUB_NETDB_H

#include <sys/socket.h>
#include <cstddef>
#include <cstdint>

#ifdef __cplusplus
extern "C"
{
#endif

#ifndef NI_MAXHOST
#define NI_MAXHOST 1025
#endif
#ifndef NI_MAXSERV
#define NI_MAXSERV 32
#endif
#ifndef NI_NUMERICHOST
#define NI_NUMERICHOST 0x01
#endif
#ifndef NI_NUMERICSERV
#define NI_NUMERICSERV 0x02
#endif

#ifndef AI_PASSIVE
#define AI_PASSIVE 0x0001
#endif
#ifndef AI_CANONNAME
#define AI_CANONNAME 0x0002
#endif
#ifndef AI_NUMERICHOST
#define AI_NUMERICHOST 0x0004
#endif
#ifndef AI_NUMERICSERV
#define AI_NUMERICSERV 0x0400
#endif

    struct addrinfo
    {
        int ai_flags;
        int ai_family;
        int ai_socktype;
        int ai_protocol;
        socklen_t ai_addrlen;
        struct sockaddr *ai_addr;
        char *ai_canonname;
        struct addrinfo *ai_next;
    };

    int getaddrinfo(const char *node,
                    const char *service,
                    const struct addrinfo *hints,
                    struct addrinfo **res);

    void freeaddrinfo(struct addrinfo *res);

    const char *gai_strerror(int errcode);

    int getnameinfo(const struct sockaddr *sa,
                    socklen_t salen,
                    char *host,
                    socklen_t hostlen,
                    char *serv,
                    socklen_t servlen,
                    int flags);

#ifdef __cplusplus
}
#endif

#endif // CPP_TCP_STUB_NETDB_H