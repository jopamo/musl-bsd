#ifndef MUSL_BSD_LINUX_FD_CALL_H
#define MUSL_BSD_LINUX_FD_CALL_H

#include <errno.h>
#include <unistd.h>

/* The supported LP64 musl ABIs read six long words, including unused slots.
   These operations return a descriptor, zero, or -1 with errno. */
static inline int linux_fd_call(long nr, long a, long b, long c, long d, long e)
{
    if (nr < 0) {
        errno = ENOSYS;
        return -1;
    }
    return (int)syscall(nr, a, b, c, d, e, 0L);
}

#endif
