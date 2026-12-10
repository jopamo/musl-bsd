#define _BSD_SOURCE 1
#include <musl-bsd/pidfd.h>
#include <errno.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifndef SYS_pidfd_open
#define SYS_pidfd_open (-1L)
#endif
#ifndef SYS_pidfd_getfd
#define SYS_pidfd_getfd (-1L)
#endif
#ifndef SYS_pidfd_send_signal
#define SYS_pidfd_send_signal (-1L)
#endif

static int pidfd_call(long nr, long a, long b, long c, long d)
{
    if (nr < 0) {
        errno = ENOSYS;
        return -1;
    }
    /* musl's public syscall consumes six long words on this ABI. */
    return (int)syscall(nr, a, b, c, d, 0L, 0L);
}

int pidfd_open(pid_t pid, unsigned int flags)
{
    return pidfd_call(SYS_pidfd_open, pid, flags, 0, 0);
}

int pidfd_getfd(int pidfd, int targetfd, unsigned int flags)
{
    return pidfd_call(SYS_pidfd_getfd, pidfd, targetfd, flags, 0);
}

int pidfd_send_signal(int pidfd, int sig, siginfo_t *info, unsigned int flags)
{
    return pidfd_call(SYS_pidfd_send_signal, pidfd, sig, (long)info, flags);
}
