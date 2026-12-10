#ifndef MUSL_BSD_NATIVE_ARGP_DISPATCH_H
#define MUSL_BSD_NATIVE_ARGP_DISPATCH_H

#include "argp-groups.h"

/* Drive the supplied tree only; the CLI layer adds built-in options. */
int musl_bsd_argp_dispatch(const struct argp *, int, char **, unsigned, int *, void *);

#endif
