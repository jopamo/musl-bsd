#ifndef MUSL_BSD_NATIVE_ARGP_GROUPS_H
#define MUSL_BSD_NATIVE_ARGP_GROUPS_H

#include "argp-lookup.h"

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
