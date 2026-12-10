#include "argp-synopsis.h"
#include <stdlib.h>
#include <string.h>

struct listing {
    struct argp_format *out;
    const struct argp_groups *groups;
    struct argp_columns c;
    const struct order *previous;
    int separate, suppressed;
};

static int margins(struct listing *l, size_t left, size_t wrap)
{
    return musl_bsd_fmt_margins(l->out, (struct argp_margins){left, l->c.right, (ssize_t)wrap}, NULL);
}

static int newline(struct listing *l)
{
    return musl_bsd_fmt_putc(l->out, '\n') == EOF ? -1 : 0;
}

static int pad(struct listing *l, size_t target, int separator)
{
    static const char spaces[] = "                                ";
    size_t col;
    if (musl_bsd_fmt_point(l->out, &col))
        return -1;
    /* Leave the separator pending with the spelling it precedes. A point
       query after writing the space would commit it before it can wrap. */
    if (separator && col >= target)
        return musl_bsd_fmt_puts(l->out, " ");
    while (col < target) {
        size_t n = target - col;
        if (n > sizeof(spaces) - 1)
            n = sizeof(spaces) - 1;
        if (musl_bsd_fmt_write(l->out, spaces, n) != n)
            return -1;
        col += n;
    }
    return 0;
}

static const char *filtered(struct listing *l, const struct argp *owner, int key, const char *s)
{
    if (owner && owner->help_filter)
        return owner->help_filter(key, s, musl_bsd_argp_group_input(l->groups, owner));
    return s;
}

static int header(struct listing *l, const struct argp *owner, const char *text)
{
    const char *s = filtered(l, owner, ARGP_KEY_HELP_HEADER, text);
    if (!s)
        return 0;
    l->separate = 1;
    int failed = *s && ((l->previous && newline(l)) || pad(l, l->c.header, 0) || margins(l, l->c.header, l->c.header) ||
                        musl_bsd_fmt_puts(l->out, s) || margins(l, 0, 0) || newline(l));
    if (s != text)
        free((void *)s);
    return failed ? -1 : 0;
}

static int within(const struct argp_cluster *scope, const struct argp_cluster *ancestor)
{
    while (scope && scope != ancestor)
        scope = scope->parent;
    return scope != NULL;
}

static int description(struct listing *l, const struct order *o)
{
    const char *text = o->base->doc, *s = filtered(l, o->owner, o->base->key, text);
    int failed = 0;
    if (s && *s) {
        size_t col, target = l->c.text;
        failed = musl_bsd_fmt_point(l->out, &col) || margins(l, target, target) ||
                 (col < target       ? pad(l, target, 0)
                  : col - target > 3 ? newline(l)
                                     : musl_bsd_fmt_puts(l->out, "   ")) ||
                 musl_bsd_fmt_puts(l->out, s);
    }
    if (s != text)
        free((void *)s);
    return failed || margins(l, 0, 0) || newline(l) ? -1 : 0;
}

static int row(struct listing *l, const struct spelling *items, size_t n)
{
    const struct order *o = &items->order;
    if (!items->key && !items->name)
        return header(l, o->owner, o->base->doc);
    if (l->separate && l->previous && l->previous->group != o->group && newline(l))
        return -1;
    const struct argp_cluster *cl = o->scope;
    if (cl && cl->header && *cl->header && (!l->previous || !within(l->previous->scope, cl)) &&
        header(l, cl->owner, cl->header))
        return -1;

    int printed = 0, doc = !!(o->base->flags & OPTION_DOC);
    const char *arg = o->base->arg;
    int optional = !!(o->base->flags & OPTION_ARG_OPTIONAL);
    for (int longs = 0; longs <= 1; ++longs) {
        size_t col = !longs ? l->c.short_opt : doc ? l->c.doc_opt : l->c.long_opt;
        if (margins(l, 0, col))
            return -1;
        for (size_t i = 0; i < n; ++i) {
            const struct spelling *s = items + i;
            if (longs ? !s->name : !s->key)
                continue;
            if ((printed && musl_bsd_fmt_putc(l->out, ',') == EOF) || pad(l, col, printed))
                return -1;
            printed = 1;
            if (longs) {
                if (musl_bsd_fmt_printf(l->out, doc ? "%s" : "--%s", s->name) < 0 ||
                    (!doc && arg && musl_bsd_fmt_printf(l->out, optional ? "[=%s]" : "=%s", arg) < 0))
                    return -1;
            } else {
                if (musl_bsd_fmt_printf(l->out, "-%c", s->key) < 0)
                    return -1;
                if (arg && !doc && o->name && !l->c.duplicate_args)
                    l->suppressed = 1;
                else if (arg && musl_bsd_fmt_printf(l->out, optional ? "[%s]" : " %s", arg) < 0)
                    return -1;
            }
        }
    }
    return description(l, o);
}

int musl_bsd_write_rows(const struct argp_synopsis *p, struct argp_format *f, const struct argp *root,
                        const struct argp_groups *gs, struct argp_columns c)
{
    struct listing l = {.out = f, .groups = gs, .c = c};
    for (size_t i = 0; i < p->count;) {
        const struct spelling *s = p->items + i;
        size_t end = i + 1;
        while (end < p->count && p->items[end].order.row == s->order.row)
            ++end;
        if (row(&l, s, end - i))
            return -1;
        l.previous = &s->order;
        i = end;
    }
    if (l.suppressed && c.duplicate_note) {
        static const char note[] = "Mandatory or optional arguments to long options are also mandatory or "
                                   "optional for any corresponding short options.";
        const char *s = filtered(&l, gs ? root : NULL, ARGP_KEY_HELP_DUP_ARGS_NOTE, note);
        int failed = s && *s && (newline(&l) || musl_bsd_fmt_puts(f, s) || newline(&l));
        if (s != note)
            free((void *)s);
        if (failed)
            return -1;
    }
    return 0;
}
