#pragma once

#ifndef _SYS_EVENTFD_H_STUB
#define _SYS_EVENTFD_H_STUB

#ifdef __cplusplus
extern "C"
{
#endif

    /*
     * Linux eventfd flags.
     *
     * Real values from Linux headers:
     * EFD_SEMAPHORE = 1
     * EFD_CLOEXEC   = 02000000 octal = 524288 decimal
     * EFD_NONBLOCK  = 00004000 octal = 2048 decimal
     */

#ifndef EFD_SEMAPHORE
#define EFD_SEMAPHORE 1
#endif

#ifndef EFD_CLOEXEC
#define EFD_CLOEXEC 524288
#endif

#ifndef EFD_NONBLOCK
#define EFD_NONBLOCK 2048
#endif

    int eventfd(unsigned int initval, int flags);

#ifdef __cplusplus
}
#endif

#endif /* _SYS_EVENTFD_H_STUB */