#define _GNU_SOURCE
#include "argp-cursor.h"
#include <string.h>

static void reverse(char **argv, int lo, int hi)
{
    while (lo < --hi) {
        char *tmp = argv[lo];
        argv[lo++] = argv[hi];
        argv[hi] = tmp;
    }
}

/* Rotate skipped operands behind intervening option slots (and values).
   Leave argv untouched while a callback can still observe the old order. */
static void settle(struct argp_cursor *c)
{
    if (c->first != c->limit && c->limit < c->next) {
        reverse(c->argv, c->first, c->limit);
        reverse(c->argv, c->limit, c->next);
        reverse(c->argv, c->first, c->next);
    }
    c->first += c->next - c->limit;
    c->limit = c->next;
}

static struct argp_event option(struct argp_cursor *c, struct argp_match m, char *value, const char *spelling,
                                int short_form)
{
    struct argp_event e = {.kind = ARGP_OPTION, .match = m, .spelling = spelling, .short_form = short_form};
    if (m.status != ARGP_FOUND)
        e.kind = m.status == ARGP_AMBIGUOUS ? ARGP_AMBIGUOUS_OPTION : ARGP_UNKNOWN_OPTION;
    else if (m.option->arg || m.base->arg) {
        if (short_form)
            c->cluster = NULL; /* the suffix belongs to this option */
        if (!value && !((m.option->flags | m.base->flags) & OPTION_ARG_OPTIONAL)) {
            if (c->next == c->argc)
                e.kind = ARGP_MISSING_VALUE;
            else
                value = c->argv[c->next++];
        }
        e.value = value;
    } else if (!short_form && value)
        e.kind = ARGP_UNEXPECTED_VALUE;
    return e;
}

struct argp_event musl_bsd_argp_next(struct argp_cursor *c, const struct argp_lookup_group *groups, size_t count)
{
    if (c->next < 0 || c->next > c->argc)
        return (struct argp_event){.kind = ARGP_BAD_POSITION};
    if (c->next < c->quoted)
        c->operands_only = c->quoted = 0;
    if (c->limit > c->next)
        c->limit = c->next;
    if (c->first > c->limit)
        c->first = c->limit;

    for (;;) {
        char *key = c->cluster;
        struct argp_match m;
        if (key) {
            m = musl_bsd_argp_short(groups, count, (unsigned char)*key);
        } else {
            if (c->next == c->argc) {
                if (c->first == c->limit)
                    return (struct argp_event){.kind = ARGP_DONE};
                settle(c);
                c->next = c->first;
                c->first = c->limit = 0;
                c->operands_only = 1;
            }
            char *s = c->argv[c->next];
            if (c->operands_only || s[0] != '-' || !s[1]) {
                if (!c->operands_only && c->order == ARGP_PERMUTE) {
                    settle(c);
                    c->limit = ++c->next;
                    continue;
                }
                if (c->order == ARGP_STOP_AT_OPERAND)
                    c->operands_only = 1;
                ++c->next;
                return (struct argp_event){.kind = ARGP_OPERAND, .value = s};
            }
            ++c->next;
            if (s[1] == '-' && !s[2]) {
                if (c->first != c->limit) {
                    settle(c);
                    c->next = c->first;
                    c->first = c->limit = 0;
                }
                c->quoted = c->next;
                c->operands_only = 1;
                continue;
            }
            key = s + 1;
            if (s[1] != '-' && (!c->long_only || !s[2]))
                m = musl_bsd_argp_short(groups, count, (unsigned char)*key);
            else
                m = (struct argp_match){0};
            if (s[1] == '-' || (c->long_only && m.status != ARGP_FOUND)) {
                char *name = key + (s[1] == '-');
                char *end = strchrnul(name, '=');
                m = musl_bsd_argp_long(groups, count, name, end - name);
                return option(c, m, *end ? end + 1 : NULL, s, 0);
            }
        }
        c->cluster = key[1] ? key + 1 : NULL;
        return option(c, m, c->cluster, key, 1);
    }
}
