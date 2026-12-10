#ifndef MUSL_BSD_NATIVE_ARGP_CLI_H
#define MUSL_BSD_NATIVE_ARGP_CLI_H

#include "argp-report.h"

extern const char *argp_program_version;
extern void (*argp_program_version_hook)(FILE *, struct argp_state *);
int musl_bsd_argp_parse(const struct argp *, int, char **, unsigned, int *, void *);
#endif
