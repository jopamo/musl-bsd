#define _POSIX_C_SOURCE 200809L
#include "argp-help.h"
#include "argp-format.h"
#include <stdlib.h>
#include <string.h>

static int emit(struct argp_format *f, const char *s, size_t n, int blank)
{
    size_t col;
    if ((blank && musl_bsd_fmt_putc(f, '\n') == EOF) || musl_bsd_fmt_write(f, s, n) != n ||
        musl_bsd_fmt_point(f, &col) || (col && musl_bsd_fmt_putc(f, '\n') == EOF))
        return -1;
    return 1;
}

/* Return whether this node supplied text, not the number of bytes. An
   empty pre-section is still a section; NULL lets the next child supply it. */
int musl_bsd_argp_doc_part(struct argp_format *f, const struct argp *node, void *input, int post, int blank)
{
    const char *doc = node->doc, *cut = doc ? strchr(doc, '\v') : NULL;
    const char *part = post ? (cut ? cut + 1 : NULL) : doc;
    char *prefix = NULL;
    if (node->help_filter && !post && cut) {
        prefix = strndup(doc, (size_t)(cut - doc));
        if (!prefix)
            return -1;
        part = prefix;
    }
    const char *s = node->help_filter
                        ? node->help_filter(post ? ARGP_KEY_HELP_POST_DOC : ARGP_KEY_HELP_PRE_DOC, part, input)
                        : part;
    int rc = 0;
    if (s) {
        size_t n = !post && cut && !node->help_filter ? (size_t)(cut - doc) : strlen(s);
        rc = emit(f, s, n, blank);
    }
    if (s != part)
        free((void *)s);
    free(prefix);
    if (post && rc >= 0 && node->help_filter) {
        char *extra = node->help_filter(ARGP_KEY_HELP_EXTRA, NULL, input);
        if (extra) {
            rc = emit(f, extra, strlen(extra), blank || rc);
            free(extra);
        }
    }
    return rc;
}
