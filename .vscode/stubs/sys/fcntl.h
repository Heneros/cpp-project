#pragma once

#ifndef CPP_TCP_STUB_FCNTL_H
#define CPP_TCP_STUB_FCNTL_H

#ifdef __cplusplus
extern "C"
{
#endif

// Значения флагов для Windows/VS Code
#ifndef F_GETFL
#define F_GETFL 3
#endif

#ifndef F_SETFL
#define F_SETFL 4
#endif

#ifndef O_NONBLOCK
#define O_NONBLOCK 04000
#endif

#ifndef F_SETFD
#define F_SETFD 2
#endif

#ifndef FD_CLOEXEC
#define FD_CLOEXEC 1
#endif

    // Сама функция
    int fcntl(int fd, int cmd, ... /* arg */);

#ifdef __cplusplus
}
#endif
#endif // CPP_TCP_STUB_FCNTL_H