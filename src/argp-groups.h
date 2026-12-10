#ifndef MUSL_BSD_NATIVE_ARGP_GROUPS_H
#define MUSL_BSD_NATIVE_ARGP_GROUPS_H

#include "argp-lookup.h"
#include <errno.h>
#include <stdio.h>

struct argp_state;
typedef int (*argp_parser_t)(int, char *, struct argp_state *);
struct argp_child {
    const struct argp *argp;
    int flags;
    const char *header;
    int group;
};
struct argp {
    const struct argp_option *options;
    argp_parser_t parser;
    const char *args_doc, *doc;
    const struct argp_child *children;
    char *(*help_filter)(int, const char *, void *);
    const char *argp_domain;
};
struct argp_state {
    const struct argp *root_argp;
    int argc;
    char **argv;
    int next;
    unsigned flags, arg_num;
    int quoted;
    void *input, **child_inputs, *hook;
    char *name;
    FILE *err_stream, *out_stream;
    void *pstate;
};

#define ARGP_ERR_UNKNOWN E2BIG
enum {
    ARGP_KEY_END = 0x1000001,
    ARGP_KEY_NO_ARGS,
    ARGP_KEY_INIT,
    ARGP_KEY_SUCCESS,
    ARGP_KEY_ERROR,
    ARGP_KEY_ARGS,
    ARGP_KEY_FINI
};

struct argp_groups {
    struct argp_lookup_group *group;
    size_t count;
};

/* First group for this definition, not necessarily the invoking group. */
void *musl_bsd_argp_group_input(const struct argp_groups *, const struct argp *);

/* init takes an empty owner and a state prepared by the parse driver.
   On failure the owner is empty; on success finish takes ownership. */
int musl_bsd_argp_groups_init(struct argp_groups *, struct argp_state *, void *);
int musl_bsd_argp_group_call(struct argp_lookup_group *, struct argp_state *, int, char *);
int musl_bsd_argp_groups_finish(struct argp_groups *, struct argp_state *, int, int *);

#endif
