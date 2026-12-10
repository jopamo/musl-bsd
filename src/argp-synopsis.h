#ifndef MUSL_BSD_NATIVE_ARGP_SYNOPSIS_H
#define MUSL_BSD_NATIVE_ARGP_SYNOPSIS_H

#include "argp-format.h"
#include "argp-lookup.h"

struct argp_cluster {
    const struct argp_cluster *parent;
    size_t depth, sibling, serial;
    int group;
};

struct argp_synopsis {
    struct spelling *items;
    size_t count, capacity;
    unsigned char claimed[128];
    unsigned special;
};

/* Add tables in discovery order, before sorting or writing anything. */
int musl_bsd_synopsis_add(struct argp_synopsis *, const struct argp_option *, const struct argp_cluster *);
int musl_bsd_synopsis_write(struct argp_synopsis *, struct argp_format *, size_t right);

#endif
