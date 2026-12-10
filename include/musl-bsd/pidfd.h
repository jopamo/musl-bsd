#ifndef MUSL_BSD_NATIVE_PIDFD_H
#define MUSL_BSD_NATIVE_PIDFD_H

#include <signal.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

int pidfd_open(pid_t, unsigned int);
int pidfd_getfd(int, int, unsigned int);
/* siginfo_t needs a POSIX, X/Open, BSD or GNU namespace on musl. */
#if defined(_POSIX_SOURCE) || defined(_POSIX_C_SOURCE) || defined(_XOPEN_SOURCE) || \
    defined(_BSD_SOURCE) || defined(_GNU_SOURCE)
int pidfd_send_signal(int, int, siginfo_t *, unsigned int);
#endif

#ifdef __cplusplus
}
#endif
#endif
