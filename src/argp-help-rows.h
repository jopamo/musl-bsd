#ifndef MUSL_BSD_NATIVE_ARGP_HELP_ROWS_H
#define MUSL_BSD_NATIVE_ARGP_HELP_ROWS_H

#include "argp-groups.h"

#define ARGP_KEY_HELP_HEADER 0x2000003
#define ARGP_KEY_HELP_DUP_ARGS_NOTE 0x2000005

struct argp_columns {
    size_t right, short_opt, long_opt, doc_opt, text, header;
    int duplicate_args, duplicate_note;
};

/* Render the option listing only, with caller-selected columns. */
int musl_bsd_argp_option_rows(FILE *, const struct argp *, const struct argp_groups *, struct argp_columns);

#endif
