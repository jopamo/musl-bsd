#ifndef MUSL_BSD_NATIVE_ARGP_HELP_H
#define MUSL_BSD_NATIVE_ARGP_HELP_H

#include "argp-help-rows.h"
#include "argp-usage.h"
#include "argp-dispatch.h"

#define ARGP_HELP_USAGE 0x01
#define ARGP_HELP_SHORT_USAGE 0x02
#define ARGP_HELP_SEE 0x04
#define ARGP_HELP_LONG 0x08
#define ARGP_HELP_PRE_DOC 0x10
#define ARGP_HELP_POST_DOC 0x20
#define ARGP_HELP_DOC (ARGP_HELP_PRE_DOC | ARGP_HELP_POST_DOC)
#define ARGP_HELP_BUG_ADDR 0x40
extern const char *musl_bsd_argp_program_bug_address;
#define ARGP_KEY_HELP_PRE_DOC 0x2000001
#define ARGP_KEY_HELP_POST_DOC 0x2000002
#define ARGP_KEY_HELP_EXTRA 0x2000004

struct argp_settings {
    struct argp_columns columns;
    size_t indent;
};
struct argp_format;
int musl_bsd_argp_doc_part(struct argp_format *, const struct argp *, void *input, int post, int blank);
int musl_bsd_argp_read_settings(struct argp_settings *, FILE *errors, const char *name);
/* C-locale sections only. No exits or implicit built-in parser. */
int musl_bsd_argp_help(FILE *, const struct argp *, const struct argp_state *, unsigned flags, const char *name);
#endif
