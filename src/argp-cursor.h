#ifndef MUSL_BSD_NATIVE_ARGP_CURSOR_H
#define MUSL_BSD_NATIVE_ARGP_CURSOR_H

#include "argp-lookup.h"

/* Zero initialize private progress fields. next starts at the first slot
   to parse. argv slots are writable; their strings are borrowed. */
struct argp_cursor {
    char **argv;
    int argc, next, quoted;
    enum argp_order { ARGP_PERMUTE, ARGP_IN_SEQUENCE, ARGP_STOP_AT_OPERAND } order;
    int long_only;
    int first, limit; /* postponed operand range [first, limit) */
    int operands_only;
    char *cluster;
};

enum argp_event_kind {
    ARGP_DONE,
    ARGP_OPERAND,
    ARGP_OPTION,
    ARGP_UNKNOWN_OPTION,
    ARGP_AMBIGUOUS_OPTION,
    ARGP_MISSING_VALUE,
    ARGP_UNEXPECTED_VALUE,
    ARGP_BAD_POSITION
};
struct argp_event {
    enum argp_event_kind kind;
    struct argp_match match;
    char *value;
    /* Short key byte or full long token, for diagnostics. */
    const char *spelling;
    int short_form;
};

struct argp_event musl_bsd_argp_next(struct argp_cursor *, const struct argp_lookup_group *, size_t);

#endif
