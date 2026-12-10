#define _GNU_SOURCE
#include "argp-help.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum field { DUP, NOTE, SHORT, LONG, DOC, TEXT, HEADER, INDENT, RIGHT, FIELDS };
static const char *const names[FIELDS] = {"dup-args",     "dup-args-note", "short-opt-col",
                                          "long-opt-col", "doc-opt-col",   "opt-doc-col",
                                          "header-col",   "usage-indent",  "rmargin"};
static const int defaults[FIELDS] = {0, 1, 2, 6, 2, 29, 1, 12, 79};

static const char *spaces(const char *p)
{
    return p + strspn(p, " \t\n\r\v\f");
}

static int letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static int digit(char c)
{
    return c >= '0' && c <= '9';
}

/* Bad values stop the scan; unknown fields and missing integer values
   consume only that field. Validate related margins after all assignments. */
static int scan(const char *p, int *values, FILE *err, const char *name)
{
    while (*(p = spaces(p))) {
        const char *key = p;
        if (!letter(*p))
            return err && fprintf(err, "%s: Garbage in ARGP_HELP_FMT: %s\n", name, p) < 0 ? -1 : 0;
        do {
            ++p;
        } while (letter(*p) || digit(*p) || *p == '-' || *p == '_');
        size_t n = (size_t)(p - key);
        p = spaces(p);
        int number = *p == '=', val = 1;
        if (number) {
            p = spaces(p + 1);
            if (!digit(*p))
                goto invalid;
            val = 0;
            do {
                int d = *p++ - '0';
                if (val > (INT_MAX - d) / 10)
                    goto invalid;
                val = val * 10 + d;
            } while (digit(*p));
            p = spaces(p);
        }
        if (*p && *p != ',')
            goto invalid;
        if (!number && n >= 3 && !memcmp(key, "no-", 3)) {
            key += 3;
            n -= 3;
            val = 0;
        }
        size_t id = 0;
        while (id < FIELDS && (strlen(names[id]) != n || memcmp(names[id], key, n)))
            ++id;
        if (id == FIELDS || (!number && id > NOTE)) {
            const char *msg =
                id == FIELDS ? "Unknown ARGP_HELP_FMT parameter" : "ARGP_HELP_FMT parameter requires a value";
            if (err && fprintf(err, "%s: %.*s: %s\n", name, (int)(n < INT_MAX ? n : INT_MAX), key, msg) < 0)
                return -1;
        } else
            values[id] = val;
        if (*p)
            ++p;
        continue;
    invalid:
        return err && fprintf(err, "%s: Invalid value in ARGP_HELP_FMT: %s\n", name, key) < 0 ? -1 : 0;
    }
    return 0;
}

int musl_bsd_argp_read_settings(struct argp_settings *out, FILE *err, const char *name)
{
    int v[FIELDS];
    memcpy(v, defaults, sizeof(v));
    const char *env = secure_getenv("ARGP_HELP_FMT");
    if (env && *env) {
        /* Writing diagnostics can invoke application code on a custom sink. */
        char *snapshot = strdup(env);
        if (!snapshot)
            return -1;
        int rc = scan(snapshot, v, err, name);
        free(snapshot);
        if (rc)
            return -1;
        int bad = v[RIGHT] < 2 || v[TEXT] > INT_MAX - 3;
        for (int i = SHORT; i < RIGHT; ++i)
            bad |= v[i] >= v[RIGHT];
        if (bad) {
            if (err && fprintf(err, "%s: Invalid margins in ARGP_HELP_FMT\n", name) < 0)
                return -1;
            memcpy(v, defaults, sizeof(v));
        }
    }
    *out =
        (struct argp_settings){{v[RIGHT], v[SHORT], v[LONG], v[DOC], v[TEXT], v[HEADER], v[DUP], v[NOTE]}, v[INDENT]};
    return 0;
}
