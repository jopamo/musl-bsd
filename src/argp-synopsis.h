#ifndef MUSL_BSD_NATIVE_ARGP_SYNOPSIS_H
#define MUSL_BSD_NATIVE_ARGP_SYNOPSIS_H

#include "argp-format.h"
#include "argp-help-rows.h"

struct argp_cluster {
    const struct argp_cluster *parent;
    const struct argp *owner;
    const char *header;
    size_t depth, sibling, serial;
    int group;
};

struct order {
    const struct argp_cluster *scope;
    const struct argp *owner;
    const struct argp_option *base;
    size_t row;
    int group, doc, key;
    const char *name;
};
struct spelling {
    struct order order;
    const char *name, *arg;
    int key, optional, no_usage;
    size_t serial;
};

struct argp_synopsis {
    struct spelling *items;
    size_t count, capacity;
    unsigned char claimed[128];
    unsigned special;
    int long_help;
};

/* Add tables in discovery order, before sorting or writing anything. */
int musl_bsd_synopsis_add(struct argp_synopsis *, const struct argp *, const struct argp_cluster *);
void musl_bsd_synopsis_sort(struct argp_synopsis *);
int musl_bsd_write_rows(const struct argp_synopsis *, struct argp_format *, const struct argp *,
                        const struct argp_groups *, struct argp_columns);
int musl_bsd_synopsis_write(struct argp_synopsis *, struct argp_format *, size_t right);

#endif
