#ifndef MUSL_BSD_NATIVE_ARGP_USAGE_H
#define MUSL_BSD_NATIVE_ARGP_USAGE_H

#include "argp-groups.h"

#define ARGP_KEY_HELP_ARGS_DOC 0x2000006

/* Standalone usage in the C locale. Borrows the tree, name and sink;
   returns -1 on error. An I/O error may leave a prefix in the sink. */
int musl_bsd_argp_usage(FILE *, const struct argp *, const char *, size_t right, size_t indent, int compact);

/* State and active group inputs are borrowed only for this call. */
int musl_bsd_argp_state_usage(FILE *, const struct argp_state *, size_t right, size_t indent, int compact);

#endif
