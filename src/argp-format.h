#ifndef MUSL_BSD_NATIVE_ARGP_FORMAT_H
#define MUSL_BSD_NATIVE_ARGP_FORMAT_H

#include <stdio.h>
#include <sys/types.h>

struct argp_format;
struct argp_margins {
    size_t left, right;
    ssize_t wrap;
};
struct argp_format *musl_bsd_fmt_open(FILE *, size_t, size_t, ssize_t);
int musl_bsd_fmt_close(struct argp_format *);
size_t musl_bsd_fmt_write(struct argp_format *, const char *, size_t);
int musl_bsd_fmt_puts(struct argp_format *, const char *);
int musl_bsd_fmt_putc(struct argp_format *, int);
int musl_bsd_fmt_printf(struct argp_format *, const char *, ...) __attribute__((format(printf, 2, 3)));
int musl_bsd_fmt_point(struct argp_format *, size_t *);
int musl_bsd_fmt_margins(struct argp_format *, struct argp_margins, struct argp_margins *old);

#endif
