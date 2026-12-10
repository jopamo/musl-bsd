#include "argp-format.h"
#include <errno.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

struct bytes {
    char *data;
    size_t len, cap;
};
struct argp_format {
    FILE *file;
    struct argp_margins margins;
    struct bytes raw, output;
    size_t column, sent;
    int at_start, retry;
};

static int valid(struct argp_margins m)
{
    return m.left < m.right && m.right <= PTRDIFF_MAX && (m.wrap < 0 || (size_t)m.wrap < m.right);
}

static int reserve(struct bytes *b, size_t n)
{
    if (n <= b->cap - b->len)
        return 0;
    if (n > PTRDIFF_MAX - b->len) {
        errno = EOVERFLOW;
        return -1;
    }
    size_t cap = b->len + n;
    if (b->cap <= PTRDIFF_MAX / 2 && cap < 2 * b->cap)
        cap = 2 * b->cap;
    char *data = realloc(b->data, cap);
    if (!data)
        return -1;
    b->data = data;
    b->cap = cap;
    return 0;
}

/* NULL source denotes padding. */
static int append(struct bytes *b, const char *p, size_t n)
{
    if (!n)
        return 0;
    if (reserve(b, n))
        return -1;
    if (p)
        memcpy(b->data + b->len, p, n);
    else
        memset(b->data + b->len, ' ', n);
    b->len += n;
    return 0;
}

static int blank(char c)
{
    return c == ' ' || c == '\t';
}

/* Render a single physical line, excluding its terminating newline. */
static int line(struct argp_format *f, const char *p, size_t n, size_t *column)
{
    const struct argp_margins m = f->margins;
    while (n) {
        size_t room = *column < m.right ? m.right - *column : 0;
        if (n < room)
            break;
        if (m.wrap < 0) {
            if (n > SIZE_MAX - *column) {
                errno = EOVERFLOW;
                return -1;
            }
            *column += n;
            return append(&f->output, p, room ? room - 1 : 0);
        }
        /* Find a separator at or before the right margin. If none fits,
           keep the overlong word intact rather than splitting its bytes. */
        size_t after = room < n ? room + 1 : n;
        while (after && !blank(p[after - 1]))
            --after;
        size_t take = after;
        if (after) {
            while (take && blank(p[take - 1]))
                --take;
        } else {
            take = room;
            while (take < n && !blank(p[take]))
                ++take;
            if (take == n)
                break;
            after = take + 1;
            while (after < n && blank(p[after]))
                ++after;
        }
        if (append(&f->output, p, take) || append(&f->output, "\n", 1) || append(&f->output, NULL, (size_t)m.wrap))
            return -1;
        p += after;
        n -= after;
        *column = (size_t)m.wrap;
    }
    if (n > SIZE_MAX - *column) {
        errno = EOVERFLOW;
        return -1;
    }
    *column += n;
    return append(&f->output, p, n);
}

/* Publish layout only after the whole pending span has been rendered. */
static int layout(struct argp_format *f)
{
    size_t saved = f->output.len, col = f->column;
    int start = f->at_start;
    for (size_t i = 0; i < f->raw.len;) {
        const char *p = f->raw.data + i;
        size_t n = f->raw.len - i;
        const char *nl = memchr(p, '\n', n);
        if (nl)
            n = (size_t)(nl - p);
        if (start) {
            col = f->margins.left;
            if (append(&f->output, NULL, col))
                goto fail;
        }
        if (line(f, p, n, &col))
            goto fail;
        start = nl != NULL;
        if (nl) {
            if (append(&f->output, "\n", 1))
                goto fail;
            col = 0;
        }
        i += n + start;
    }
    f->column = col;
    f->at_start = start;
    f->raw.len = 0;
    return 0;
fail:
    f->output.len = saved;
    return -1;
}

static int drain(struct argp_format *f)
{
    if (layout(f))
        return -1;
    size_t n = f->output.len - f->sent;
    if (n) {
        size_t wrote = fwrite(f->output.data + f->sent, 1, n, f->file);
        f->sent += wrote;
        if (wrote != n) {
            f->retry = 1;
            return -1;
        }
    }
    f->sent = f->output.len = 0;
    f->retry = 0;
    return 0;
}

struct argp_format *musl_bsd_fmt_open(FILE *file, size_t left, size_t right, ssize_t wrap)
{
    struct argp_margins m = {left, right, wrap};
    if (!file || !valid(m)) {
        errno = EINVAL;
        return NULL;
    }
    struct argp_format *f = calloc(1, sizeof(*f));
    if (f) {
        f->file = file;
        f->margins = m;
        f->at_start = 1;
    }
    return f;
}

int musl_bsd_fmt_close(struct argp_format *f)
{
    int rc = drain(f);
    free(f->output.data);
    free(f->raw.data);
    free(f);
    return rc;
}

static int prepare(struct argp_format *f, size_t n)
{
    size_t batch = f->raw.cap ? f->raw.cap : 200;
    if (f->retry || f->output.len > batch || f->raw.len > batch - f->output.len ||
        n > batch - f->output.len - f->raw.len) {
        if (drain(f))
            return -1;
    }
    return reserve(&f->raw, !f->raw.cap && n < batch ? batch : n);
}

size_t musl_bsd_fmt_write(struct argp_format *f, const char *p, size_t n)
{
    if (!n || prepare(f, n))
        return 0;
    memcpy(f->raw.data + f->raw.len, p, n);
    f->raw.len += n;
    return n;
}

int musl_bsd_fmt_puts(struct argp_format *f, const char *s)
{
    size_t n = strlen(s);
    return musl_bsd_fmt_write(f, s, n) == n ? 0 : -1;
}

int musl_bsd_fmt_putc(struct argp_format *f, int c)
{
    char b = (char)c;
    return musl_bsd_fmt_write(f, &b, 1) ? (unsigned char)c : EOF;
}

int musl_bsd_fmt_printf(struct argp_format *f, const char *fmt, ...)
{
    size_t need = 1;
    for (;;) {
        if (prepare(f, need))
            return -1;
        size_t avail = f->raw.cap - f->raw.len;
        va_list ap;
        va_start(ap, fmt);
        int n = vsnprintf(f->raw.data + f->raw.len, avail, fmt, ap);
        va_end(ap);
        if (n < 0)
            return -1;
        if ((size_t)n < avail) {
            f->raw.len += (size_t)n;
            return n;
        }
        need = (size_t)n + 1;
    }
}

int musl_bsd_fmt_point(struct argp_format *f, size_t *point)
{
    if (layout(f))
        return -1;
    *point = f->column;
    return 0;
}

int musl_bsd_fmt_margins(struct argp_format *f, struct argp_margins m, struct argp_margins *old)
{
    if (!valid(m)) {
        errno = EINVAL;
        return -1;
    }
    if (layout(f))
        return -1;
    if (old)
        *old = f->margins;
    f->margins = m;
    return 0;
}
