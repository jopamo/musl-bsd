#define _BSD_SOURCE 1
#include <musl-bsd/pidfd.h>
#include <sys/syscall.h>
#include "linux-fd-call.h"

#ifndef SYS_pidfd_open
#define SYS_pidfd_open (-1L)
#endif
#ifndef SYS_pidfd_getfd
#define SYS_pidfd_getfd (-1L)
#endif
#ifndef SYS_pidfd_send_signal
#define SYS_pidfd_send_signal (-1L)
#endif

int pidfd_open(pid_t pid, unsigned int flags)
{
    return linux_fd_call(SYS_pidfd_open, pid, flags, 0, 0, 0);
}

int pidfd_getfd(int pidfd, int targetfd, unsigned int flags)
{
    return linux_fd_call(SYS_pidfd_getfd, pidfd, targetfd, flags, 0, 0);
}

int pidfd_send_signal(int pidfd, int sig, siginfo_t *info, unsigned int flags)
{
    return linux_fd_call(SYS_pidfd_send_signal, pidfd, sig, (long)info, flags, 0);
}
