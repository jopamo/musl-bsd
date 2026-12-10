#include "argp-synopsis.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static int fold(int c)
{
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static int end(const struct argp_option *o)
{
    return !o->name && !o->key && !o->doc && !o->group;
}

static void doc_key(struct order *order)
{
    const unsigned char *s = (const unsigned char *)order->name;
    while (*s == ' ' || (*s >= '\t' && *s <= '\r'))
        ++s;
    order->doc = *s != '-';
    while (*s && !(fold(*s) >= 'a' && fold(*s) <= 'z') && !(*s >= '0' && *s <= '9'))
        ++s;
    order->name = (const char *)s;
}

static int append(struct argp_synopsis *p, struct spelling s)
{
    if (p->count == p->capacity) {
        if (p->capacity > SIZE_MAX / sizeof(s) / 2) {
            errno = EOVERFLOW;
            return -1;
        }
        size_t cap = p->capacity ? 2 * p->capacity : 16;
        struct spelling *items = realloc(p->items, cap * sizeof(s));
        if (!items)
            return -1;
        p->capacity = cap;
        p->items = items;
    }
    s.serial = p->count;
    p->items[p->count++] = s;
    return 0;
}

int musl_bsd_synopsis_add(struct argp_synopsis *p, const struct argp *node, const struct argp_cluster *scope)
{
    const struct argp_option *o = node->options;
    int group = 0;
    while (o && !end(o)) {
        const struct argp_option *base = o;
        if (base->flags & OPTION_ALIAS) {
            errno = EINVAL;
            return -1;
        }
        if (base->group)
            group = base->group;
        else if (!base->name && !base->key) {
            if (group == INT_MAX) {
                errno = EOVERFLOW;
                return -1;
            }
            ++group;
        }
        struct order order = {.scope = scope, .group = group, .owner = node, .base = base, .row = p->count};
        size_t first = p->count;
        do {
            int key = o->key;
            if (key < 32 || key > 126 || o->flags & OPTION_DOC || p->claimed[key])
                key = 0;
            else
                p->claimed[key] = 1;
            if (!(o->flags & OPTION_HIDDEN)) {
                if (!order.key)
                    order.key = key;
                if (!order.name)
                    order.name = o->name;
                if (o->name) {
                    unsigned bit = !strcmp(o->name, "help") ? 1u : !strcmp(o->name, "version") ? 2u : 0u;
                    if (bit && !(p->special & bit)) {
                        order.group = -1;
                        p->special |= bit;
                    }
                }
                int flags = o->flags | base->flags;
                if ((p->long_help || !(flags & OPTION_NO_USAGE)) && (key || o->name)) {
                    struct spelling s = {.name = o->name,
                                         .arg = o->arg ? o->arg : base->arg,
                                         .key = key,
                                         .optional = flags & OPTION_ARG_OPTIONAL,
                                         .no_usage = flags & OPTION_NO_USAGE};
                    if (append(p, s))
                        return -1;
                }
            }
            ++o;
        } while (!end(o) && (o->flags & OPTION_ALIAS));
        if (p->long_help && first == p->count && !base->key && !base->name && !(base->flags & OPTION_HIDDEN)) {
            if (append(p, (struct spelling){0}))
                return -1;
        }
        if (order.name && base->flags & OPTION_DOC)
            doc_key(&order);
        for (size_t i = first; i < p->count; ++i)
            p->items[i].order = order;
    }
    return 0;
}

static int by_group(int l, int r)
{
    if ((l < 0) != (r < 0))
        return l < 0 ? 1 : -1;
    return (l > r) - (l < r);
}

/* Compare at the first branch below the common scope. A cluster follows
   local entries of equal group; sibling clusters of equal group appear in
   reverse child order. Discovery order resolves merged-tree index ties. */
static int by_scope(struct order l, struct order r)
{
    const struct argp_cluster *a = l.scope, *b = r.scope, *ac = NULL, *bc = NULL;
    while (a != b) {
        size_t ad = a ? a->depth : 0, bd = b ? b->depth : 0;
        if (ad >= bd) {
            ac = a;
            a = a->parent;
        }
        if (bd >= ad) {
            bc = b;
            b = b->parent;
        }
    }
    int groups = by_group(ac ? ac->group : l.group, bc ? bc->group : r.group);
    if (groups)
        return groups;
    if (!ac || !bc)
        return ac ? 1 : -1;
    if (ac->sibling != bc->sibling)
        return ac->sibling > bc->sibling ? -1 : 1;
    return ac->serial < bc->serial ? -1 : 1;
}

static int compare(const void *a, const void *b)
{
    const struct spelling *x = a, *y = b;
    struct order l = x->order, r = y->order;
    if (l.scope != r.scope)
        return by_scope(l, r);
    if (l.group != r.group)
        return by_group(l.group, r.group);
    if (l.doc != r.doc)
        return l.doc - r.doc;
    if ((!l.name && !l.key) != (!r.name && !r.key))
        return !l.name && !l.key ? -1 : 1;
    int lc = l.key ? l.key : l.name ? (unsigned char)*l.name : 0;
    int rc = r.key ? r.key : r.name ? (unsigned char)*r.name : 0;
    if (fold(lc) != fold(rc))
        return fold(lc) - fold(rc);
    /* Make equal initials a total order: lowercase short, long names,
       uppercase short. Keep aliases and remaining ties in table order. */
    int lt = !l.key ? 1 : lc != fold(lc) ? 2 : 0, rt = !r.key ? 1 : rc != fold(rc) ? 2 : 0;
    if (lt != rt)
        return lt - rt;
    if (!l.key && !r.key && l.name && r.name) {
        const unsigned char *ls = (const unsigned char *)l.name, *rs = (const unsigned char *)r.name;
        while (*ls && fold(*ls) == fold(*rs)) {
            ++ls;
            ++rs;
        }
        if (fold(*ls) != fold(*rs))
            return fold(*ls) - fold(*rs);
    }
    return (x->serial > y->serial) - (x->serial < y->serial);
}

void musl_bsd_synopsis_sort(struct argp_synopsis *p)
{
    if (p->count)
        qsort(p->items, p->count, sizeof(*p->items), compare);
}

int musl_bsd_synopsis_write(struct argp_synopsis *p, struct argp_format *f, size_t right)
{
    if (!p->count)
        return 0;
    char keys[128];
    size_t n = 0;
    for (size_t i = 0; i < p->count; ++i)
        if (!p->items[i].no_usage && p->items[i].key && !p->items[i].arg)
            keys[n++] = (char)p->items[i].key;
    keys[n] = 0;
    if (n && musl_bsd_fmt_printf(f, " [-%s]", keys) < 0)
        return -1;
    for (size_t i = 0; i < p->count; ++i) {
        const struct spelling *s = p->items + i;
        if (s->no_usage || !s->key || !s->arg)
            continue;
        if (s->optional) {
            if (musl_bsd_fmt_printf(f, " [-%c[%s]]", s->key, s->arg) < 0)
                return -1;
        } else {
            size_t col;
            if (musl_bsd_fmt_point(f, &col))
                return -1;
            size_t room = col < right ? right - col : 0;
            if (musl_bsd_fmt_putc(f, room <= 6 || strlen(s->arg) >= room - 6 ? '\n' : ' ') == EOF ||
                musl_bsd_fmt_printf(f, "[-%c %s]", s->key, s->arg) < 0)
                return -1;
        }
    }
    for (size_t i = 0; i < p->count; ++i) {
        const struct spelling *s = p->items + i;
        if (s->no_usage || !s->name)
            continue;
        int rc = s->arg ? musl_bsd_fmt_printf(f, s->optional ? " [--%s[=%s]]" : " [--%s=%s]", s->name, s->arg)
                        : musl_bsd_fmt_printf(f, " [--%s]", s->name);
        if (rc < 0)
            return -1;
    }
    return 0;
}
