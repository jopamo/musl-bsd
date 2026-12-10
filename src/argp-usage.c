#include "argp-usage.h"
#include "argp-format.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct pattern {
    const struct argp *node;
    const struct argp_child *child;
    size_t parent, digit;
    size_t index;
    const char *fixed, *next_fixed;
    int more;
};
struct usage {
    struct pattern *rows;
    size_t count, capacity;
    int has_options;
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
            const struct argp *child = p->child++->argp;
            if (child->children)
                for (size_t i = at; i != SIZE_MAX; i = u->rows[i].parent)
                    if (u->rows[i].node == child) {
                        errno = ELOOP;
                        return -1;
                    }
            if (push(u, child, at))
                return -1;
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
    char *filtered = node->help_filter ? node->help_filter(ARGP_KEY_HELP_ARGS_DOC, doc, NULL) : NULL;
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

int musl_bsd_argp_short_usage(FILE *stream, const struct argp *root, const char *name, size_t right, size_t indent)
{
    if (!root || !name || indent >= right || right > PTRDIFF_MAX) {
        errno = EINVAL;
        return -1;
    }
    struct argp_margins prefix = {0, right, (ssize_t)indent}, body = {indent, right, (ssize_t)indent};
    struct argp_format *f = musl_bsd_fmt_open(stream, 0, right, prefix.wrap);
    if (!f)
        return -1;
    struct usage u = {0};
    int rc = prepare(&u, root);
    const char *label = "Usage: ";
    while (!rc) {
        if (musl_bsd_fmt_printf(f, "%s%s", label, name) < 0 || musl_bsd_fmt_margins(f, body, NULL) ||
            (u.has_options && musl_bsd_fmt_puts(f, " [OPTION...]"))) {
            rc = -1;
            break;
        }
        for (size_t i = 0; !rc && i < u.count; ++i)
            rc = operand(f, u.rows + i, right);
        if (!rc && (musl_bsd_fmt_margins(f, prefix, NULL) || musl_bsd_fmt_putc(f, '\n') == EOF))
            rc = -1;
        if (rc || !advance(&u))
            break;
        label = "  or:  ";
    }
    int saved = errno;
    free(u.rows);
    int close_rc = musl_bsd_fmt_close(f);
    if (rc)
        errno = saved;
    return rc ? rc : close_rc;
}
