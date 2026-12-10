#define _POSIX_C_SOURCE 200809L
#include <musl-bsd/fts.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct walk {
    FTS pub;
    FTSENT parent, init;
    int stopped;
};

struct record {
    struct stat stat;
    FTSENT entry; /* Variable-length name is last. */
};

static FTSENT *new_entry(FTSENT *parent, const char *name)
{
    size_t n = strlen(name);
    if (n >= UINT_MAX || n > (size_t)PTRDIFF_MAX - sizeof(struct record)) {
        errno = ENAMETOOLONG;
        return NULL;
    }
    struct record *r = calloc(1, sizeof(*r) + n);
    if (!r)
        return NULL;
    FTSENT *e = &r->entry;
    e->fts_parent = parent;
    e->fts_level = parent->fts_level + 1;
    e->fts_statp = &r->stat;
    e->fts_symfd = -1;
    e->fts_namelen = n;
    e->fts_instr = FTS_NOINSTR;
    memcpy(e->fts_name, name, n + 1);
    return e;
}

static void drop(FTSENT *e)
{
    free((char *)e - offsetof(struct record, entry));
}

static void drop_list(FTSENT *e)
{
    while (e) {
        FTSENT *next = e->fts_link;
        drop(e);
        e = next;
    }
}

static void classify(FTSENT *e, int dirfd)
{
    struct stat *st = e->fts_statp;
    if (fstatat(dirfd, e->fts_name, st, AT_SYMLINK_NOFOLLOW) < 0) {
        e->fts_errno = errno;
        e->fts_info = FTS_NS;
    } else if (S_ISDIR(st->st_mode)) {
        e->fts_ino = st->st_ino;
        e->fts_dev = st->st_dev;
        e->fts_nlink = st->st_nlink;
        e->fts_info = FTS_D;
        for (FTSENT *p = e->fts_parent; p->fts_level >= 0; p = p->fts_parent) {
            if (p->fts_dev == e->fts_dev && p->fts_ino == e->fts_ino) {
                e->fts_cycle = p;
                e->fts_info = FTS_DC;
                break;
            }
        }
    } else {
        e->fts_info = S_ISLNK(st->st_mode) ? FTS_SL : S_ISREG(st->st_mode) ? FTS_F : FTS_DEFAULT;
    }
}

/* Split by count: recursion depth is bounded by the width of size_t. */
static FTSENT *sorted(FTS *f, FTSENT *a, size_t count)
{
    if (!f->fts_compar || count < 2)
        return a;
    FTSENT *mid = a;
    for (size_t i = 1; i < count / 2; ++i)
        mid = mid->fts_link;
    FTSENT *b = mid->fts_link;
    mid->fts_link = NULL;
    a = sorted(f, a, count / 2);
    b = sorted(f, b, count - count / 2);
    FTSENT *head, **out = &head;
    while (a && b) {
        const FTSENT *left = a, *right = b;
        FTSENT **take = f->fts_compar(&left, &right) <= 0 ? &a : &b;
        *out = *take;
        *take = (*take)->fts_link;
        out = &(*out)->fts_link;
    }
    *out = a ? a : b;
    return head;
}

FTS *fts_open(char *const *argv, int options, int (*compar)(const FTSENT **, const FTSENT **))
{
    if (!argv || (options & ~FTS_OPTIONMASK)) {
        errno = EINVAL;
        return NULL;
    }
    if (!(options & FTS_NOCHDIR) || (options & ~(FTS_PHYSICAL | FTS_NOCHDIR))) {
        errno = ENOTSUP;
        return NULL;
    }
    struct walk *w = calloc(1, sizeof(*w));
    if (!w)
        return NULL;
    FTS *f = &w->pub;
    f->fts_options = options | FTS_PHYSICAL;
    f->fts_rfd = -1;
    f->fts_compar = compar;
    f->fts_cur = &w->init;
    w->parent.fts_level = FTS_ROOTPARENTLEVEL;
    w->init.fts_parent = &w->parent;
    w->init.fts_info = FTS_INIT;
    FTSENT **tail = &w->init.fts_link;
    size_t n = 0;
    for (; *argv; ++argv, ++n) {
        if (!**argv) {
            errno = ENOENT;
            goto fail;
        }
        FTSENT *e = new_entry(&w->parent, *argv);
        if (!e)
            goto fail;
        e->fts_accpath = e->fts_name;
        classify(e, AT_FDCWD);
        *tail = e;
        tail = &e->fts_link;
    }
    w->init.fts_link = sorted(f, w->init.fts_link, n);
    return f;
fail:
    {
        int err = errno;
        fts_close(f);
        errno = err;
        return NULL;
    }
}

/* Publish only a complete batch, after closing the directory. */
static FTSENT *discover(FTS *f, FTSENT *p)
{
    int fd = openat(AT_FDCWD, f->fts_path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        p->fts_errno = errno;
        p->fts_info = FTS_DNR;
        return NULL;
    }
    FTSENT *list = NULL, **tail = &list;
    size_t n = 0;
    struct stat st;
    int err = 0;
    if (fstat(fd, &st) < 0)
        err = errno;
    else if (p->fts_dev != st.st_dev || p->fts_ino != st.st_ino)
        err = ENOENT;
    DIR *dir = err ? NULL : fdopendir(fd);
    if (!dir) {
        if (!err)
            err = errno;
        close(fd);
    } else {
        for (;;) {
            errno = 0;
            struct dirent *de = readdir(dir);
            if (!de) {
                err = errno;
                break;
            }
            if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
                continue;
            if (p->fts_level == INT_MAX) {
                err = EOVERFLOW;
                break;
            }
            FTSENT *e = new_entry(p, de->d_name);
            if (!e) {
                err = errno;
                break;
            }
            classify(e, fd);
            *tail = e;
            tail = &e->fts_link;
            ++n;
        }
        if (closedir(dir) < 0 && !err)
            err = errno;
    }
    if (err) {
        drop_list(list);
        p->fts_info = FTS_ERR;
        p->fts_errno = errno = err;
        return NULL;
    }
    return sorted(f, list, n);
}

static FTSENT *visit(FTS *f, FTSENT *e)
{
    f->fts_cur = e; /* Own e and its remaining siblings even on failure. */
    size_t prefix = e->fts_level ? e->fts_parent->fts_pathlen : 0;
    int slash = prefix && f->fts_path[prefix - 1] != '/';
    if (prefix + slash >= UINT_MAX - e->fts_namelen) {
        errno = ENAMETOOLONG;
        goto fail;
    }
    unsigned need = prefix + slash + e->fts_namelen + 1;
    if (need > f->fts_pathlen) {
        unsigned capacity = f->fts_pathlen <= UINT_MAX / 2 ? 2 * f->fts_pathlen : UINT_MAX;
        if (capacity < need)
            capacity = need;
        char *path = realloc(f->fts_path, capacity);
        if (!path)
            goto fail;
        f->fts_path = path;
        f->fts_pathlen = capacity;
        for (FTSENT *p = e->fts_parent; p->fts_level >= 0; p = p->fts_parent)
            p->fts_path = p->fts_accpath = path;
    }
    if (slash)
        f->fts_path[prefix++] = '/';
    memcpy(f->fts_path + prefix, e->fts_name, e->fts_namelen + 1);
    e->fts_path = e->fts_accpath = f->fts_path;
    e->fts_pathlen = need - 1;
    if (!e->fts_level) {
        char *leaf = strrchr(e->fts_name, '/');
        if (leaf && (leaf != e->fts_name || leaf[1])) {
            e->fts_namelen = strlen(leaf + 1);
            memmove(e->fts_name, leaf + 1, e->fts_namelen + 1);
        }
        f->fts_dev = e->fts_dev;
    }
    return e;
fail:
    ((struct walk *)f)->stopped = errno;
    f->fts_options |= FTS_STOP;
    return NULL;
}

FTSENT *fts_read(FTS *f)
{
    if (!f) {
        errno = EINVAL;
        return NULL;
    }
    struct walk *w = (struct walk *)f;
    FTSENT *p = f->fts_cur;
    if (w->stopped || !p) {
        errno = w->stopped;
        return NULL;
    }
    if (p->fts_info == FTS_D) {
        FTSENT *child = p->fts_instr == FTS_SKIP ? NULL : discover(f, p);
        p->fts_instr = FTS_NOINSTR;
        if (child)
            return visit(f, child);
        if (p->fts_info == FTS_D)
            p->fts_info = FTS_DP;
        return p;
    }
    FTSENT *next = p->fts_link, *parent = p->fts_parent;
    if (p != &w->init)
        drop(p);
    if (next)
        return visit(f, next);
    if (parent != &w->parent) {
        f->fts_path[parent->fts_pathlen] = '\0';
        parent->fts_info = FTS_DP;
        return f->fts_cur = parent;
    }
    f->fts_cur = NULL;
    errno = 0;
    return NULL;
}

FTSENT *fts_children(FTS *f, int instruction)
{
    if (!f || (instruction && instruction != FTS_NAMEONLY)) {
        errno = EINVAL;
        return NULL;
    }
    errno = 0;
    if (f->fts_cur && f->fts_cur->fts_info == FTS_INIT)
        return f->fts_cur->fts_link;
    if (f->fts_cur && f->fts_cur->fts_info == FTS_D)
        errno = ENOTSUP;
    return NULL;
}

int fts_set(FTS *f, FTSENT *e, int instruction)
{
    if (!f || !e || instruction < 0 || instruction > FTS_SKIP) {
        errno = EINVAL;
        return 1;
    }
    if (e != f->fts_cur || instruction == FTS_AGAIN || instruction == FTS_FOLLOW) {
        errno = ENOTSUP;
        return -1;
    }
    e->fts_instr = instruction;
    return 0;
}

int fts_close(FTS *f)
{
    if (!f)
        return 0;
    struct walk *w = (struct walk *)f;
    FTSENT *p = f->fts_cur;
    if (p == &w->init)
        p = p->fts_link;
    while (p && p != &w->parent) {
        FTSENT *parent = p->fts_parent;
        drop_list(p);
        p = parent;
    }
    free(f->fts_path);
    free(w);
    return 0;
}
