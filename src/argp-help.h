#ifndef MUSL_BSD_NATIVE_ARGP_HELP_H
#define MUSL_BSD_NATIVE_ARGP_HELP_H

#include "argp-help-rows.h"
#include "argp-usage.h"
#include "argp-dispatch.h"

struct argp_settings {
    struct argp_columns columns;
    size_t indent;
};
struct argp_format;
int musl_bsd_argp_doc_part(struct argp_format *, const struct argp *, void *input, int post, int blank);
int musl_bsd_argp_read_settings(struct argp_settings *, FILE *errors, const char *name);
/* C-locale sections only. No exits or implicit built-in parser. */
int musl_bsd_argp_help(FILE *, const struct argp *, const struct argp_state *, unsigned flags, const char *name);
#endif
