#include "argp-usage.h"
#include "argp-help.h"
#include "argp-synopsis.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct pattern {
    const struct argp *node;
    const struct argp_child *child;
    size_t parent, digit, sibling;
    size_t index;
    const char *fixed, *next_fixed;
    void *input;
    int more;
};
struct usage {
    struct pattern *rows;
    size_t count, capacity;
    int has_options, clustered;
};

static int push(struct usage *u, const struct argp *node, size_t parent)
{
    if (u->count == u->capacity) {
        if (u->capacity > SIZE_MAX / sizeof(*u->rows) / 2) {
            errno = EOVERFLOW;
            return -1;
        }
        size_t cap = u->capacity ? 2 * u->capacity : 8;
        struct pattern *p = realloc(u->rows, cap * sizeof(*p));
        if (!p)
            return -1;
        u->rows = p;
        u->capacity = cap;
    }
    const struct argp_option *o = node->options;
    if (o && (o->key || o->name || o->doc || o->group))
        u->has_options = 1;
    u->rows[u->count++] =
        (struct pattern){.node = node, .child = node->children, .parent = parent, .fixed = node->args_doc};
    return 0;
}

/* Rows print in discovery order. Digits advance in completion order:
   children before parents, earlier siblings before later ones. */
static int prepare(struct usage *u, const struct argp *root)
{
    if (push(u, root, SIZE_MAX))
        return -1;
    size_t at = 0, digits = 0;
    while (at != SIZE_MAX) {
        struct pattern *p = u->rows + at;
        if (p->child && p->child->argp) {
            const struct argp_child *edge = p->child++;
            const struct argp *child = edge->argp;
            if (edge->group || edge->header)
                u->clustered = 1;
            if (child->children)
                for (size_t i = at; i != SIZE_MAX; i = u->rows[i].parent)
                    if (u->rows[i].node == child) {
                        errno = ELOOP;
                        return -1;
                    }
            if (push(u, child, at))
                return -1;
            u->rows[u->count - 1].sibling = (size_t)(edge - u->rows[at].node->children);
            at = u->count - 1;
        } else {
            u->rows[digits++].digit = at;
            at = p->parent;
        }
    }
    return 0;
}

static int operand(struct argp_format *f, struct pattern *p, size_t right)
{
    const struct argp *node = p->node;
    const char *doc = node->args_doc;
    char *filtered = node->help_filter ? node->help_filter(ARGP_KEY_HELP_ARGS_DOC, doc, p->input) : NULL;
    const char *s = node->help_filter ? filtered : p->fixed;
    p->more = 0;
    int rc = 0;
    if (s) {
        size_t n = strcspn(s, "\n");
        if (node->help_filter) {
            /* The filter may replace or shorten the list on every call. */
            size_t i = 0;
            while (i < p->index && s[n]) {
                s += n + 1;
                n = strcspn(s, "\n");
                ++i;
            }
            p->index = i;
        }
        p->more = s[n] != '\0';
        if (!node->help_filter && p->more)
            p->next_fixed = s + n + 1;
        size_t col;
        if (musl_bsd_fmt_point(f, &col) ||
            musl_bsd_fmt_putc(f, col >= right || n + 1 >= right - col ? '\n' : ' ') == EOF ||
            musl_bsd_fmt_write(f, s, n) != n)
            rc = -1;
    }
    if (filtered != doc)
        free(filtered);
    return rc;
}

static int advance(struct usage *u)
{
    for (size_t i = 0; i < u->count; ++i) {
        struct pattern *p = u->rows + u->rows[i].digit;
        if (p->more) {
            if (p->node->help_filter)
                ++p->index;
            else
                p->fixed = p->next_fixed;
            return 1;
        }
        p->fixed = p->node->args_doc;
        p->index = 0;
    }
    return 0;
}

struct section {
    struct argp_cluster local;
    const struct argp_cluster *scope;
};

static int collect(const struct usage *u, struct section **storage, struct argp_synopsis *options)
{
    struct section *sections = NULL;
    if (u->clustered && !(sections = calloc(u->count, sizeof(*sections))))
        return -1;
    *storage = sections;
    for (size_t i = 0; i < u->count; ++i) {
        const struct pattern *row = u->rows + i;
        const struct argp_cluster *scope = NULL;
        if (sections && i) {
            size_t parent = row->parent;
            scope = sections[parent].scope;
            const struct argp_child *edge = u->rows[parent].node->children + row->sibling;
            if (edge->group || edge->header) {
                sections[i].local = (struct argp_cluster){.parent = scope,
                                                          .owner = u->rows[parent].node,
                                                          .header = edge->header,
                                                          .depth = scope ? scope->depth + 1 : 1,
                                                          .sibling = row->sibling,
                                                          .serial = i,
                                                          .group = edge->group};
                scope = &sections[i].local;
            }
            sections[i].scope = scope;
        }
        if (musl_bsd_synopsis_add(options, row->node, scope))
            return -1;
    }
    musl_bsd_synopsis_sort(options);
    return 0;
}

static int write_usage(struct usage *u, struct argp_synopsis *options, struct argp_format *f, const char *name,
                       size_t right, size_t indent, int compact)
{
    struct argp_margins prefix = {0, right, (ssize_t)indent}, body = {indent, right, (ssize_t)indent};
    const char *label = "Usage: ";
    do {
        if (musl_bsd_fmt_margins(f, prefix, NULL) || musl_bsd_fmt_printf(f, "%s%s", label, name) < 0 ||
            musl_bsd_fmt_margins(f, body, NULL) ||
            (compact ? u->has_options && musl_bsd_fmt_puts(f, " [OPTION...]")
                     : musl_bsd_synopsis_write(options, f, right)))
            return -1;
        for (size_t i = 0; i < u->count; ++i)
            if (operand(f, u->rows + i, right))
                return -1;
        if (musl_bsd_fmt_margins(f, (struct argp_margins){0, right, 0}, NULL) || musl_bsd_fmt_putc(f, '\n') == EOF)
            return -1;
        compact = 1;
        label = "  or:  ";
    } while (advance(u));
    return 0;
}

static int compose(struct argp_format *f, struct usage *u, struct argp_synopsis *opts, const struct argp_groups *gs,
                   const struct argp *note_owner, const char *name, unsigned flags, struct argp_settings layout)
{
    int printed = 0;
    if (flags & (ARGP_HELP_USAGE | ARGP_HELP_SHORT_USAGE)) {
        if (write_usage(u, opts, f, name, layout.columns.right, layout.indent, flags & ARGP_HELP_SHORT_USAGE))
            return -1;
        printed = 1;
    }
    if (flags & ARGP_HELP_PRE_DOC) {
        for (size_t i = 0; i < u->count; ++i) {
            int rc = musl_bsd_argp_doc_part(f, u->rows[i].node, u->rows[i].input, 0, 0);
            if (rc < 0)
                return -1;
            if (rc) {
                printed = 1;
                break;
            }
        }
    }
    if (flags & ARGP_HELP_SEE) {
        if (musl_bsd_fmt_printf(f, "Try `%s --help' or `%s --usage' for more information.\n", name, name) < 0)
            return -1;
        printed = 1;
    }
    if ((flags & ARGP_HELP_LONG) && u->has_options) {
        if ((printed && musl_bsd_fmt_putc(f, '\n') == EOF) ||
            musl_bsd_write_rows(opts, f, note_owner, gs, layout.columns))
            return -1;
        printed = 1;
    }
    if (flags & ARGP_HELP_POST_DOC) {
        for (size_t i = 0; i < u->count; ++i) {
            int rc = musl_bsd_argp_doc_part(f, u->rows[i].node, u->rows[i].input, 1, printed);
            if (rc < 0)
                return -1;
            printed |= rc;
        }
    }
    if ((flags & ARGP_HELP_BUG_ADDR) && argp_program_bug_address &&
        ((printed && musl_bsd_fmt_putc(f, '\n') == EOF) ||
         musl_bsd_fmt_printf(f, "Report bugs to %s.\n", argp_program_bug_address) < 0))
        return -1;
    return 0;
}

static int render(FILE *stream, const struct argp *root, const char *name, unsigned flags, struct argp_settings layout,
                  const struct argp_groups *gs, const struct argp *note_owner)
{
    struct argp_columns c = layout.columns;
    if (!root || !name || layout.indent >= c.right || c.right > PTRDIFF_MAX ||
        ((flags & ARGP_HELP_LONG) && (c.short_opt >= c.right || c.long_opt >= c.right || c.doc_opt >= c.right ||
                                      c.text >= c.right || c.header >= c.right))) {
        errno = EINVAL;
        return -1;
    }
    struct argp_format *f = musl_bsd_fmt_open(stream, 0, c.right, 0);
    if (!f)
        return -1;
    struct usage u = {0};
    struct argp_synopsis options = {.long_help = !!(flags & ARGP_HELP_LONG)};
    struct section *sections = NULL;
    int rc = flags & (ARGP_HELP_USAGE | ARGP_HELP_SHORT_USAGE | ARGP_HELP_DOC | ARGP_HELP_LONG) ? prepare(&u, root) : 0;
    if (!rc && u.has_options && (options.long_help || ((flags & ARGP_HELP_USAGE) && !(flags & ARGP_HELP_SHORT_USAGE))))
        rc = collect(&u, &sections, &options);
    if (!rc && gs && (flags & (ARGP_HELP_USAGE | ARGP_HELP_SHORT_USAGE | ARGP_HELP_DOC)))
        for (size_t i = 0; i < u.count; ++i)
            if (u.rows[i].node->help_filter)
                u.rows[i].input = musl_bsd_argp_group_input(gs, u.rows[i].node);
    if (!rc)
        rc = compose(f, &u, &options, gs, note_owner, name, flags, layout);
    int saved = errno;
    free(options.items);
    free(sections);
    free(u.rows);
    int close_rc = musl_bsd_fmt_close(f);
    if (rc)
        errno = saved;
    return rc ? rc : close_rc;
}

int musl_bsd_argp_option_rows(FILE *stream, const struct argp *root, const struct argp_groups *gs,
                              struct argp_columns c)
{
    return render(stream, root, "", ARGP_HELP_LONG, (struct argp_settings){.columns = c}, gs, gs ? root : NULL);
}

int musl_bsd_argp_usage(FILE *stream, const struct argp *root, const char *name, size_t right, size_t indent,
                        int compact)
{
    return render(stream, root, name, compact ? ARGP_HELP_SHORT_USAGE : ARGP_HELP_USAGE,
                  (struct argp_settings){.columns.right = right, .indent = indent}, NULL, NULL);
}

int musl_bsd_argp_state_usage(FILE *stream, const struct argp_state *state, size_t right, size_t indent, int compact)
{
    if (!state) {
        errno = EINVAL;
        return -1;
    }
    if (!stream || (state->flags & ARGP_NO_ERRS))
        return 0;
    return render(stream, state->root_argp, state->name ? state->name : "(null)",
                  compact ? ARGP_HELP_SHORT_USAGE : ARGP_HELP_USAGE,
                  (struct argp_settings){.columns.right = right, .indent = indent}, state->pstate, state->root_argp);
}

int musl_bsd_argp_help(FILE *stream, const struct argp *root, const struct argp_state *state, unsigned flags,
                       const char *name)
{
    if (!stream || (state && (state->flags & ARGP_NO_ERRS)))
        return 0;
    if (flags & ~(ARGP_HELP_USAGE | ARGP_HELP_SHORT_USAGE | ARGP_HELP_DOC | ARGP_HELP_LONG | ARGP_HELP_SEE |
                  ARGP_HELP_BUG_ADDR | ARGP_HELP_LONG_ONLY)) {
        errno = EINVAL;
        return -1;
    }
    if (state) {
        root = state->root_argp;
        name = state->name;
    }
    static const struct argp empty;
    if (!root)
        root = &empty;
    if (!name)
        name = "(null)";
    struct argp_settings layout;
    if (musl_bsd_argp_read_settings(&layout, state ? state->err_stream : stderr, name))
        return -1;
    return render(stream, root, name, flags, layout, state ? state->pstate : NULL, state ? root : NULL);
}

void argp_help(const struct argp *root, FILE *stream, unsigned flags, char *name)
{
    musl_bsd_argp_help(stream, root, NULL, flags & ~(ARGP_HELP_EXIT_ERR | ARGP_HELP_EXIT_OK), name);
}
