#define _GNU_SOURCE
#include <musl-bsd/error.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned int error_message_count;
int error_one_per_line;
void (*error_print_progname)(void);

struct location {
    const char *file;
    unsigned int line;
};

/* Called only under the stderr lock. A null filename is a cacheable key;
   it must be distinguishable from a failed attempt to remember a name. */
static int duplicate(const struct location *where)
{
    static char *name;
    static unsigned int line;
    static int valid;

    if (valid && (where->file == name || (name && where->file && !strcmp(name, where->file)))) {
        if (line == where->line)
            return 1;
    } else {
        char *copy = where->file ? strdup(where->file) : NULL;
        free(name);
        name = copy;
        valid = !where->file || copy;
    }
    line = where->line;
    return 0;
}

static void report(int status, int errnum, const struct location *where, const char *format, va_list args)
{
    int prior;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &prior);
    fflush(stdout);
    flockfile(stderr);
    if (where && error_one_per_line && duplicate(where)) {
        status = 0;
    } else {
        if (error_print_progname) {
            error_print_progname();
        } else if (program_invocation_name && *program_invocation_name) {
            fputs(program_invocation_name, stderr);
            fputs(where ? ":" : ": ", stderr);
        }
        if (where) {
            if (where->file)
                fprintf(stderr, "%s:%u: ", where->file, where->line);
            else
                fputc(' ', stderr);
        }
        vfprintf(stderr, format, args);
        if (errnum)
            fprintf(stderr, ": %s", strerror(errnum));
        fputc('\n', stderr);
        ++error_message_count;
        fflush(stderr);
    }
    funlockfile(stderr);

    /* Exit handlers can use stderr from another thread. Do not deliver a
       pending cancellation between committing a fatal message and exit. */
    if (status)
        exit(status);
    pthread_setcancelstate(prior, NULL);
}

void error(int status, int errnum, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    report(status, errnum, NULL, format, args);
    va_end(args);
}

void error_at_line(int status, int errnum, const char *file, unsigned int line, const char *format, ...)
{
    const struct location where = {file, line};
    va_list args;
    va_start(args, format);
    report(status, errnum, &where, format, args);
    va_end(args);
}
