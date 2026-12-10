#ifndef MUSL_BSD_NATIVE_ARGP_HELP_ROWS_H
#define MUSL_BSD_NATIVE_ARGP_HELP_ROWS_H

#include "argp-groups.h"

struct argp_columns {
    size_t right, short_opt, long_opt, doc_opt, text, header;
    int duplicate_args, duplicate_note;
};

/* Render the option listing only, with caller-selected columns. */
int musl_bsd_argp_option_rows(FILE *, const struct argp *, const struct argp_groups *, struct argp_columns);

#endif
