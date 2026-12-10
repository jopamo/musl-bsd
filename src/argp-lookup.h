#ifndef MUSL_BSD_NATIVE_ARGP_LOOKUP_H
#define MUSL_BSD_NATIVE_ARGP_LOOKUP_H

#include <stddef.h>

struct argp_option {
    const char *name;
    int key;
    const char *arg;
    int flags;
    const char *doc;
    int group;
};

#define OPTION_ARG_OPTIONAL 0x01
#define OPTION_HIDDEN 0x02
#define OPTION_ALIAS 0x04
#define OPTION_DOC 0x08
#define OPTION_NO_USAGE 0x10

/* Groups in callback discovery order; tables and match pointers are borrowed. */
struct argp_lookup_group {
    const struct argp_option *options;
    const struct argp *definition;
    void **incoming, **children;
    void *input, *hook;
    unsigned operands;
};

enum argp_lookup_status { ARGP_NOT_FOUND, ARGP_FOUND, ARGP_AMBIGUOUS };
struct argp_match {
    enum argp_lookup_status status;
    const struct argp_lookup_group *group;
    const struct argp_option *option;
    const struct argp_option *base;
};

struct argp_match musl_bsd_argp_short(const struct argp_lookup_group *, size_t, unsigned char key);
/* token starts after the option introducer; an attached value starts at '='. */
struct argp_match musl_bsd_argp_long(const struct argp_lookup_group *, size_t, const char *token);

#endif
