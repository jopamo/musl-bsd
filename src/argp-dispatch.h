#ifndef MUSL_BSD_NATIVE_ARGP_DISPATCH_H
#define MUSL_BSD_NATIVE_ARGP_DISPATCH_H

#include "argp-groups.h"

#define ARGP_KEY_ARG 0
#define ARGP_PARSE_ARGV0 0x01
#define ARGP_NO_ERRS 0x02
#define ARGP_NO_ARGS 0x04
#define ARGP_IN_ORDER 0x08
#define ARGP_NO_HELP 0x10
#define ARGP_NO_EXIT 0x20
#define ARGP_LONG_ONLY 0x40

/* Drive the supplied tree only. Built-in options and diagnostic output
   are separate from callback dispatch. */
int musl_bsd_argp_dispatch(const struct argp *, int, char **, unsigned, int *, void *);

#endif
