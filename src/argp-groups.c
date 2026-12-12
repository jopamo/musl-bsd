#include "argp-groups.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct frame {
    const struct argp *node;
    size_t next;
    void **children;
};
struct stack {
    struct frame local[16], *frames;
    size_t capacity;
};

static int grow(struct stack *s)
{
    if (s->capacity > SIZE_MAX / sizeof(*s->frames) / 2)
        return ENOMEM;
    struct frame *p = malloc(2 * s->capacity * sizeof(*p));
    if (!p)
        return ENOMEM;
    memcpy(p, s->frames, s->capacity * sizeof(*p));
    if (s->frames != s->local)
        free(s->frames);
    s->frames = p;
    s->capacity *= 2;
    return 0;
}

/* First count, then lay out the same borrowed tree before any callbacks.
   A child may occur repeatedly but may not refer to an active ancestor. */
static int walk(struct stack *s, const struct argp *node, struct argp_lookup_group *out, void **slots, size_t *groups,
                size_t *edges)
{
    size_t depth = 0, n = 0, used = 0;
    void **incoming = NULL;
    while (node) {
        void **children = NULL;
        if (node->options || node->parser) {
            size_t k = 0;
            if (node->children)
                while (node->children[k].argp)
                    ++k;
            if (n == SIZE_MAX || k > SIZE_MAX - used)
                return ENOMEM;
            if (out) {
                children = node->children ? slots + used : NULL;
                out[n] = (struct argp_lookup_group){
                    .options = node->options, .definition = node, .incoming = incoming, .children = children};
            }
            ++n;
            used += k;
        }
        if (node->children && node->children[0].argp) {
            if (!out)
                for (size_t i = 0; i < depth; ++i)
                    if (s->frames[i].node == node)
                        return ELOOP;
            if (depth == s->capacity) {
                int err = grow(s);
                if (err)
                    return err;
            }
            s->frames[depth++] = (struct frame){node, 0, children};
        }
        node = NULL;
        while (depth) {
            struct frame *f = &s->frames[depth - 1];
            size_t i = f->next++;
            node = f->node->children[i].argp;
            if (node) {
                incoming = f->children ? f->children + i : NULL;
                break;
            }
            --depth;
        }
    }
    *groups = n;
    *edges = used;
    return 0;
}

void *musl_bsd_argp_group_input(const struct argp_groups *gs, const struct argp *node)
{
    if (gs)
        for (size_t i = 0; i < gs->count; ++i)
            if (gs->group[i].definition == node)
                return gs->group[i].input;
    return NULL;
}

int musl_bsd_argp_group_call(struct argp_lookup_group *g, struct argp_state *st, int key, char *arg)
{
    if (!g->definition->parser)
        return ARGP_ERR_UNKNOWN;
    st->input = g->input;
    st->hook = g->hook;
    st->child_inputs = g->children;
    st->arg_num = g->operands;
    int err = g->definition->parser(key, arg, st);
    g->hook = st->hook;
    return err;
}

static int notify(struct argp_lookup_group *g, struct argp_state *st, int key)
{
    int err = musl_bsd_argp_group_call(g, st, key, NULL);
    return err == ARGP_ERR_UNKNOWN ? 0 : err;
}

int musl_bsd_argp_groups_finish(struct argp_groups *gs, struct argp_state *st, int err, int *end)
{
    if (!err) {
        if (st->next == st->argc) {
            for (size_t i = 0; !err && i < gs->count; ++i)
                if (!gs->group[i].operands)
                    err = notify(gs->group + i, st, ARGP_KEY_NO_ARGS);
            for (size_t i = gs->count; !err && i; --i)
                err = notify(gs->group + i - 1, st, ARGP_KEY_END);
        } else if (!end)
            err = EINVAL;
        if (end)
            *end = st->next;
    }
    if (err) {
        for (size_t i = 0; i < gs->count; ++i)
            notify(gs->group + i, st, ARGP_KEY_ERROR);
    } else {
        for (size_t i = gs->count; !err && i; --i)
            err = notify(gs->group + i - 1, st, ARGP_KEY_SUCCESS);
    }
    for (size_t i = gs->count; i; --i)
        notify(gs->group + i - 1, st, ARGP_KEY_FINI);
    free(gs->group);
    *gs = (struct argp_groups){0};
    st->child_inputs = st->pstate = NULL;
    return err == ARGP_ERR_UNKNOWN ? EINVAL : err;
}

int musl_bsd_argp_groups_init(struct argp_groups *gs, struct argp_state *st, void *input)
{
    struct stack s;
    s.frames = s.local;
    s.capacity = sizeof(s.local) / sizeof(*s.local);
    size_t n = 0, edges = 0;
    struct argp_lookup_group *groups = NULL;
    int err = walk(&s, st->root_argp, NULL, NULL, &n, &edges);
    if (!err && n) {
        if (n > SIZE_MAX / sizeof(*groups) || edges > (SIZE_MAX - n * sizeof(*groups)) / sizeof(void *))
            err = ENOMEM;
        else if (!(groups = malloc(n * sizeof(*groups) + edges * sizeof(void *))))
            err = ENOMEM;
        else {
            void **slots = (void **)(groups + n);
            if (edges)
                memset(slots, 0, edges * sizeof(*slots));
            err = walk(&s, st->root_argp, groups, slots, &n, &edges);
        }
    }
    if (s.frames != s.local)
        free(s.frames);
    if (err) {
        free(groups);
        return err;
    }
    gs->group = groups;
    gs->count = n;
    st->pstate = gs;
    for (size_t i = 0; i < n; ++i) {
        struct argp_lookup_group *g = groups + i;
        g->input = g->incoming ? *g->incoming : i ? NULL : input;
        if (!g->definition->parser && g->children && g->definition->children[0].argp)
            g->children[0] = g->input;
        err = notify(g, st, ARGP_KEY_INIT);
        if (err) {
            gs->count = i + 1;
            return musl_bsd_argp_groups_finish(gs, st, err, NULL);
        }
    }
    return 0;
}
