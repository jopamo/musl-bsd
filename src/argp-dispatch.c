#define _GNU_SOURCE
#include "argp-dispatch.h"
#include "argp-cursor.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int valid_position(const struct argp_state *s)
{
    return s->next >= 0 && s->next <= s->argc && (!s->argc || s->argv);
}

static int operand(struct argp_groups *gs, struct argp_state *s, struct argp_cursor *c, char *arg)
{
    /* The cursor consumed one slot. ARG sees that advance; ARGS starts
       at the unconsumed slot unless the declining callback moved next. */
    int start = --s->next;
    for (size_t i = 0; i < gs->count; ++i) {
        struct argp_lookup_group *g = gs->group + i;
        if (s->next >= s->argc)
            return EINVAL;
        ++s->next;
        int err = musl_bsd_argp_group_call(g, s, ARGP_KEY_ARG, arg);
        if (err == ARGP_ERR_UNKNOWN) {
            if (!valid_position(s) || !s->next)
                return EINVAL;
            --s->next;
            err = musl_bsd_argp_group_call(g, s, ARGP_KEY_ARGS, NULL);
            if (!err && s->next == start)
                s->next = s->argc;
        }
        if (err && err != ARGP_ERR_UNKNOWN)
            return err;
        if (!valid_position(s))
            return EINVAL;
        if (err)
            continue;
        if (s->next <= start)
            c->operands_only = 0;
        else {
            unsigned consumed = (unsigned)(s->next - start);
            if (consumed > UINT_MAX - g->operands)
                return EOVERFLOW;
            g->operands += consumed;
        }
        return 0;
    }
    return ARGP_ERR_UNKNOWN;
}

int musl_bsd_argp_dispatch(const struct argp *root, int argc, char **argv, unsigned flags, int *end, void *input)
{
    if (argc < 0 || (argc && !argv))
        return EINVAL;
    struct argp_state s = {
        .root_argp = root, .argc = argc, .argv = argv, .flags = flags, .err_stream = stderr, .out_stream = stdout};
    struct argp_groups gs = {0};
    struct argp_cursor c = {0};
    if (flags & ARGP_IN_ORDER)
        c.order = ARGP_IN_SEQUENCE;
    else if ((flags & ARGP_NO_ARGS) || getenv("POSIXLY_CORRECT"))
        c.order = ARGP_STOP_AT_OPERAND;

    int err = musl_bsd_argp_groups_init(&gs, &s, input);
    if (err)
        return err;
    if (argc && argv[0] && !(s.flags & ARGP_PARSE_ARGV0)) {
        char *slash = strrchr(argv[0], '/');
        s.name = slash ? slash + 1 : argv[0];
        s.next = 1;
    } else
        s.name = program_invocation_short_name;

    while (!err) {
        if (!valid_position(&s)) {
            err = EINVAL;
            break;
        }
        c.argc = s.argc;
        c.argv = s.argv;
        c.next = s.next;
        c.quoted = s.quoted;
        c.long_only = !!(s.flags & ARGP_LONG_ONLY);
        struct argp_event e = musl_bsd_argp_next(&c, gs.group, gs.count);
        s.next = c.next;
        s.quoted = c.quoted;
        if (e.kind == ARGP_DONE)
            break;
        if (e.kind == ARGP_OPERAND) {
            err = operand(&gs, &s, &c, e.value);
            if (err == ARGP_ERR_UNKNOWN) {
                err = 0; /* finish returns the remaining index, if requested */
                break;
            }
        } else if (e.kind == ARGP_OPTION) {
            size_t i = (size_t)(e.match.group - gs.group);
            err = musl_bsd_argp_group_call(gs.group + i, &s, e.match.option->key, e.value);
        } else
            err = EINVAL;
    }
    return musl_bsd_argp_groups_finish(&gs, &s, err, end);
}
