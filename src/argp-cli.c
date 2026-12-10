#include "argp-cli.h"
#include <stdlib.h>
#include <string.h>

/* A program may supply a definition or assign the default before parsing. */
__attribute__((weak)) const char *musl_bsd_argp_program_version;
__attribute__((weak)) void (*musl_bsd_argp_program_version_hook)(FILE *, struct argp_state *);
__attribute__((weak)) const char *musl_bsd_argp_program_bug_address;

enum { NAME = -2, USAGE = -3 };

static int control(int key, char *value, struct argp_state *s)
{
    switch (key) {
    case '?':
        musl_bsd_argp_state_help(s, s->out_stream, ARGP_HELP_STD_HELP);
        return 0;
    case USAGE:
        musl_bsd_argp_state_help(s, s->out_stream, ARGP_HELP_USAGE | ARGP_HELP_EXIT_OK);
        return 0;
    case NAME: {
        char *slash = strrchr(value, '/');
        s->name = slash ? slash + 1 : value;
        if ((s->flags & (ARGP_PARSE_ARGV0 | ARGP_NO_ERRS)) == ARGP_PARSE_ARGV0 && s->argc)
            s->argv[0] = value;
        return 0;
    }
    case 'V':
        if (musl_bsd_argp_program_version_hook)
            musl_bsd_argp_program_version_hook(s->out_stream, s);
        else if (!musl_bsd_argp_program_version)
            musl_bsd_argp_error(s, "(PROGRAM ERROR) No version known!?");
        else if (s->out_stream)
            fprintf(s->out_stream, "%s\n", musl_bsd_argp_program_version);
        if (!(s->flags & ARGP_NO_EXIT))
            exit(0);
        return 0;
    default:
        return ARGP_ERR_UNKNOWN;
    }
}

int musl_bsd_argp_parse(const struct argp *root, int argc, char **argv, unsigned flags, int *end, void *input)
{
    if (flags & ARGP_NO_HELP)
        return musl_bsd_argp_dispatch(root, argc, argv, flags, end, input);
    static const struct argp_option common[] = {{"help", '?', NULL, 0, "Give this help list", -1},
                                                {"usage", USAGE, NULL, 0, "Give a short usage message", 0},
                                                {"program-name", NAME, "NAME", OPTION_HIDDEN, NULL, 0},
                                                {0}};
    static const struct argp_option version[] = {{"version", 'V', NULL, 0, "Print program version", -1}, {0}};
    static const struct argp controls = {.options = common, .parser = control};
    static const struct argp versions = {.options = version, .parser = control};
    struct argp_child children[4] = {0};
    size_t n = 0;
    if (root)
        children[n++].argp = root;
    children[n++].argp = &controls;
    if (musl_bsd_argp_program_version || musl_bsd_argp_program_version_hook)
        children[n].argp = &versions;
    const struct argp tree = {.children = children};
    return musl_bsd_argp_dispatch(&tree, argc, argv, flags, end, input);
}
