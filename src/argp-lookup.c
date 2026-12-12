#include "argp-lookup.h"
#include <ctype.h>
#include <string.h>

static int has_entry(const struct argp_option *o)
{
    return o && (o->name || o->key || o->doc || o->group);
}

struct argp_match musl_bsd_argp_short(const struct argp_lookup_group *groups, size_t count, unsigned char key)
{
    if (key && isprint(key)) {
        for (size_t i = 0; i < count; ++i) {
            const struct argp_option *base = NULL;
            for (const struct argp_option *o = groups[i].options; has_entry(o); ++o) {
                if (!(o->flags & OPTION_ALIAS))
                    base = o;
                if (o->key == key && !(o->flags & OPTION_DOC))
                    return (struct argp_match){ARGP_FOUND, &groups[i], o, base ? base : o};
            }
        }
    }
    return (struct argp_match){0};
}

struct argp_match musl_bsd_argp_long(const struct argp_lookup_group *groups, size_t count, const char *token, size_t n)
{
    struct argp_match prefix = {0};
    for (size_t i = 0; i < count; ++i) {
        const struct argp_option *base = NULL;
        for (const struct argp_option *o = groups[i].options; has_entry(o); ++o) {
            if (!(o->flags & OPTION_ALIAS))
                base = o;
            if (!o->name || (o->flags & OPTION_DOC))
                continue;
            if (n && (o->name[0] != token[0] || strncmp(o->name + 1, token + 1, n - 1)))
                continue;
            struct argp_match m = {ARGP_FOUND, &groups[i], o, base ? base : o};
            if (!o->name[n])
                return m;
            if (prefix.status == ARGP_NOT_FOUND)
                prefix = m;
            else if (prefix.base != m.base)
                prefix = (struct argp_match){.status = ARGP_AMBIGUOUS};
        }
    }
    return prefix;
}
