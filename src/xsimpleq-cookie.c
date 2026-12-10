#define _BSD_SOURCE
#include <musl-bsd/queue.h>
#include <unistd.h>

int musl_bsd_xsimpleq_cookie(unsigned long *out)
{
    return getentropy(out, sizeof(*out));
}
