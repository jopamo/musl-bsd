#ifndef MUSL_BSD_NATIVE_ARGP_REPORT_H
#define MUSL_BSD_NATIVE_ARGP_REPORT_H

#include "argp-help.h"

#define ARGP_HELP_EXIT_ERR 0x100
#define ARGP_HELP_EXIT_OK 0x200
#define ARGP_HELP_STD_ERR (ARGP_HELP_SEE | ARGP_HELP_EXIT_ERR)
#define ARGP_HELP_STD_USAGE (ARGP_HELP_SHORT_USAGE | ARGP_HELP_STD_ERR)

#define ARGP_HELP_STD_HELP (ARGP_HELP_SHORT_USAGE | ARGP_HELP_LONG | ARGP_HELP_EXIT_OK | ARGP_HELP_DOC | ARGP_HELP_BUG_ADDR)

extern int musl_bsd_argp_err_exit_status;
void musl_bsd_argp_state_help(const struct argp_state *, FILE *, unsigned flags);
void musl_bsd_argp_usage_message(const struct argp_state *);
void musl_bsd_argp_error(const struct argp_state *, const char *, ...) __attribute__((format(printf, 2, 3)));
void musl_bsd_argp_failure(const struct argp_state *, int status, int errnum, const char *, ...)
    __attribute__((format(printf, 4, 5)));
#endif
