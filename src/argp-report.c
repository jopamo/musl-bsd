#define _GNU_SOURCE
#include "argp-report.h"
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

int musl_bsd_argp_err_exit_status = 64;

static const char *program(const struct argp_state *s)
{
    const char *name = s ? s->name : program_invocation_short_name;
    return name ? name : "(null)";
}

static FILE *errors(const struct argp_state *s)
{
    return !s ? stderr : s->flags & ARGP_NO_ERRS ? NULL : s->err_stream;
}

void musl_bsd_argp_state_help(const struct argp_state *s, FILE *out, unsigned flags)
{
    if (!out || (s && (s->flags & ARGP_NO_ERRS)))
        return;
    musl_bsd_argp_help(out, NULL, s, flags & ~(ARGP_HELP_EXIT_ERR | ARGP_HELP_EXIT_OK), program(s));
    if (!s || !(s->flags & ARGP_NO_EXIT)) {
        if (flags & ARGP_HELP_EXIT_ERR)
            exit(musl_bsd_argp_err_exit_status);
        if (flags & ARGP_HELP_EXIT_OK)
            exit(0);
    }
}

void musl_bsd_argp_usage_message(const struct argp_state *s)
{
    musl_bsd_argp_state_help(s, stderr, ARGP_HELP_STD_USAGE);
}

static void unlock(void *file)
{
    funlockfile(file);
}

/* Keep a diagnostic and its usage hint together. Unlock before exit so
   an exit handler can hand the stream off to another thread. */
static void message(FILE *out, const struct argp_state *s, int errnum, const char *fmt, va_list ap, int hint)
{
    flockfile(out);
    pthread_cleanup_push(unlock, out);
    fputs(program(s), out);
    if (fmt) {
        fputs(": ", out);
        vfprintf(out, fmt, ap);
    }
    if (errnum)
        fprintf(out, ": %s", strerror(errnum));
    putc_unlocked('\n', out);
    if (hint)
        musl_bsd_argp_help(out, NULL, s, ARGP_HELP_SEE, program(s));
    pthread_cleanup_pop(1);
}

void musl_bsd_argp_failure(const struct argp_state *s, int status, int errnum, const char *fmt, ...)
{
    FILE *out = errors(s);
    if (!out)
        return;
    va_list ap;
    va_start(ap, fmt);
    message(out, s, errnum, fmt, ap, 0);
    va_end(ap);
    if (status && (!s || !(s->flags & ARGP_NO_EXIT)))
        exit(status);
}

void musl_bsd_argp_error(const struct argp_state *s, const char *fmt, ...)
{
    FILE *out = errors(s);
    if (!out)
        return;
    va_list ap;
    va_start(ap, fmt);
    message(out, s, 0, fmt, ap, 1);
    va_end(ap);
    if (!s || !(s->flags & ARGP_NO_EXIT))
        exit(musl_bsd_argp_err_exit_status);
}
