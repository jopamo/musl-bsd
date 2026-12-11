#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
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

/* In NOSTAT mode only directory identity survives classification. */
static size_t entry_offset(const FTS *f)
{
    return f->fts_options & FTS_NOSTAT ? 0 : offsetof(struct record, entry);
}

/* Entry-local permission to reopen a directory through its final symlink. */
enum { FOLLOWED_DIR = 0x08 };

static int dot_name(const char *name)
{
    return name[0] == '.' && (!name[1] || (name[1] == '.' && !name[2]));
}

static FTSENT *new_entry(const FTS *f, FTSENT *parent, const char *name)
{
    size_t n = strlen(name);
    if (n >= UINT_MAX || n > (size_t)PTRDIFF_MAX - sizeof(struct record)) {
        errno = ENAMETOOLONG;
        return NULL;
    }
    size_t offset = entry_offset(f);
    char *allocation = calloc(1, offset + sizeof(FTSENT) + n);
    if (!allocation)
        return NULL;
    FTSENT *e = (FTSENT *)(allocation + offset);
    e->fts_parent = parent;
    e->fts_level = parent->fts_level + 1;
    e->fts_statp = offset ? (struct stat *)allocation : NULL;
    e->fts_symfd = -1;
    e->fts_namelen = n;
    e->fts_instr = FTS_NOINSTR;
    memcpy(e->fts_name, name, n + 1);
    return e;
}

static void drop(const FTS *f, FTSENT *e)
{
    free((char *)e - entry_offset(f));
}

static void drop_list(const FTS *f, FTSENT *e)
{
    while (e) {
        FTSENT *next = e->fts_link;
        drop(f, e);
        e = next;
    }
}

static void classify(FTSENT *e, int dirfd, const char *path, int follow)
{
    struct stat tmp;
    struct stat *st = e->fts_statp ? e->fts_statp : &tmp;
    e->fts_errno = 0;
    e->fts_cycle = NULL;
    e->fts_flags &= ~FOLLOWED_DIR;
    e->fts_ino = e->fts_dev = e->fts_nlink = 0;
    if (e->fts_flags & FTS_ISW) {
        memset(st, 0, sizeof(*st));
#ifdef S_IFWHT
        st->st_mode = S_IFWHT;
#endif
        e->fts_info = FTS_W;
        return;
    }
    if (fstatat(dirfd, path, st, follow ? 0 : AT_SYMLINK_NOFOLLOW) < 0) {
        int err = errno;
        if (follow && fstatat(dirfd, path, st, AT_SYMLINK_NOFOLLOW) == 0 && S_ISLNK(st->st_mode)) {
            errno = 0;
            e->fts_info = FTS_SLNONE;
            return;
        }
        memset(st, 0, sizeof(*st));
        e->fts_errno = err;
        e->fts_info = FTS_NS;
    } else if (S_ISDIR(st->st_mode)) {
        e->fts_ino = st->st_ino;
        e->fts_dev = st->st_dev;
        e->fts_nlink = st->st_nlink;
        if (e->fts_level && dot_name(e->fts_name)) {
            e->fts_info = FTS_DOT;
            return;
        }
        e->fts_info = FTS_D;
        if (follow)
            e->fts_flags |= FOLLOWED_DIR;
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

/* Consume exactly count entries, leaving the cursor at the next run.
   Halving count bounds recursion by the width of size_t. */
static FTSENT *sort_run(FTS *f, FTSENT **cursor, size_t count)
{
    if (count == 1) {
        FTSENT *e = *cursor;
        *cursor = e->fts_link;
        e->fts_link = NULL;
        return e;
    }
    FTSENT *a = sort_run(f, cursor, count / 2);
    FTSENT *b = sort_run(f, cursor, count - count / 2);
    FTSENT *head, **out = &head;
    do {
        const FTSENT *left = a, *right = b;
        FTSENT **take = f->fts_compar(&left, &right) <= 0 ? &a : &b;
        *out = *take;
        *take = (*take)->fts_link;
        out = &(*out)->fts_link;
    } while (a && b);
    *out = a ? a : b;
    return head;
}

static FTSENT *sorted(FTS *f, FTSENT *list, size_t count)
{
    return f->fts_compar && count > 1 ? sort_run(f, &list, count) : list;
}

static void discard_children(FTS *f)
{
    drop_list(f, f->fts_child);
    f->fts_child = NULL;
    f->fts_options &= ~FTS_NAMEONLY;
}

/* Growth never changes the identity of an entry. Pending roots still use
 * their own spelling for access; every visited path shares this buffer. */
static int reserve_path(FTS *f, unsigned need, FTSENT *active)
{
    if (need <= f->fts_pathlen)
        return 0;
    unsigned capacity = f->fts_pathlen <= UINT_MAX / 2 ? f->fts_pathlen * 2 : UINT_MAX;
    if (capacity < need)
        capacity = need < UINT_MAX ? need + 1 : need;
    char *path = realloc(f->fts_path, capacity);
    if (!path)
        return -1;
    f->fts_path = path;
    f->fts_pathlen = capacity;
    for (FTSENT *p = active; p && p->fts_level >= 0; p = p->fts_parent) {
        for (FTSENT *e = p; e; e = e->fts_link) {
            e->fts_path = path;
            if (e == p || e->fts_level)
                e->fts_accpath = path;
        }
    }
    return 0;
}

FTS *fts_open(char *const *argv, int options, int (*compar)(const FTSENT **, const FTSENT **))
{
    if (!argv || (options & ~FTS_OPTIONMASK)) {
        errno = EINVAL;
        return NULL;
    }
    if (options & FTS_LOGICAL)
        options = (options & ~FTS_PHYSICAL) | FTS_NOCHDIR;
    else
        options |= FTS_PHYSICAL;
    if (!(options & FTS_NOCHDIR)) {
        errno = ENOTSUP;
        return NULL;
    }
    struct walk *w = calloc(1, sizeof(*w));
    if (!w)
        return NULL;
    FTS *f = &w->pub;
    f->fts_options = options;
    f->fts_rfd = -1;
    f->fts_compar = compar;
    f->fts_cur = &w->init;
    w->parent.fts_level = FTS_ROOTPARENTLEVEL;
    w->init.fts_parent = &w->parent;
    w->init.fts_info = FTS_INIT;
    FTSENT **tail = &w->init.fts_link;
    unsigned need = 1;
    size_t n = 0;
    for (; *argv; ++argv, ++n) {
        if (!**argv) {
            errno = ENOENT;
            goto fail;
        }
        FTSENT *e = new_entry(f, &w->parent, *argv);
        if (!e)
            goto fail;
        if (need <= e->fts_namelen)
            need = e->fts_namelen + 1;
        e->fts_accpath = e->fts_name;
        classify(e, AT_FDCWD, e->fts_name, options & (FTS_LOGICAL | FTS_COMFOLLOW));
        *tail = e;
        tail = &e->fts_link;
    }
    if (reserve_path(f, need, NULL) < 0)
        goto fail;
    f->fts_path[0] = '\0';
    for (FTSENT *e = w->init.fts_link; e; e = e->fts_link)
        e->fts_path = f->fts_path;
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
enum listing { DESCENT, FULL, NAMES };
static FTSENT *discover(FTS *f, FTSENT *p, enum listing mode)
{
    int flags = O_RDONLY | O_DIRECTORY | O_CLOEXEC;
    if (!(p->fts_flags & FOLLOWED_DIR))
        flags |= O_NOFOLLOW;
    int fd = openat(AT_FDCWD, f->fts_path, flags);
    if (fd < 0) {
        p->fts_errno = errno;
        p->fts_info = mode == DESCENT ? FTS_DNR : FTS_ERR;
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
        p->fts_info = FTS_ERR;
        p->fts_errno = errno = err;
        return NULL;
    }
    unsigned prefix = p->fts_pathlen + (f->fts_path[p->fts_pathlen - 1] != '/');
    unsigned need = 0;
    int skip_leaf_stat = (f->fts_options & (FTS_PHYSICAL | FTS_NOSTAT)) == (FTS_PHYSICAL | FTS_NOSTAT);
    for (;;) {
        errno = 0;
        struct dirent *de = readdir(dir);
        if (!de) {
            err = errno;
            break;
        }
        if (!(f->fts_options & FTS_SEEDOT) && dot_name(de->d_name))
            continue;
        if (p->fts_level == INT_MAX) {
            err = EOVERFLOW;
            break;
        }
        FTSENT *e = new_entry(f, p, de->d_name);
        if (!e) {
            err = errno;
            break;
        }
        if (e->fts_namelen >= UINT_MAX - prefix) {
            drop(f, e);
            err = ENAMETOOLONG;
            break;
        }
        e->fts_pathlen = prefix + e->fts_namelen;
        if (need <= e->fts_pathlen)
            need = e->fts_pathlen + 1;
#ifdef DT_WHT
        if ((f->fts_options & FTS_WHITEOUT) && de->d_type == DT_WHT)
            e->fts_flags |= FTS_ISW;
#endif
        if (mode == NAMES || (skip_leaf_stat && de->d_type != DT_DIR && de->d_type != DT_UNKNOWN))
            e->fts_info = FTS_NSOK;
        else
            classify(e, fd, e->fts_name, f->fts_options & FTS_LOGICAL);
        *tail = e;
        tail = &e->fts_link;
        ++n;
    }
    if (closedir(dir) < 0 && !err)
        err = errno;
    if (!err && reserve_path(f, need, p) < 0)
        err = errno;
    if (err) {
        drop_list(f, list);
        p->fts_info = FTS_ERR;
        f->fts_options |= FTS_STOP;
        ((struct walk *)f)->stopped = p->fts_errno = errno = err;
        return NULL;
    }
    for (FTSENT *e = list; e; e = e->fts_link)
        e->fts_path = e->fts_accpath = f->fts_path;
    errno = 0;
    return sorted(f, list, n);
}

static FTSENT *visit(FTS *f, FTSENT *e)
{
    f->fts_cur = e;
    unsigned prefix = e->fts_level ? e->fts_parent->fts_pathlen : 0;
    int slash = prefix && f->fts_path[prefix - 1] != '/';
    if (slash)
        f->fts_path[prefix++] = '/';
    memcpy(f->fts_path + prefix, e->fts_name, e->fts_namelen + 1);
    e->fts_path = e->fts_accpath = f->fts_path;
    e->fts_pathlen = prefix + e->fts_namelen;
    if (!e->fts_level) {
        char *leaf = strrchr(e->fts_name, '/');
        if (leaf && (leaf != e->fts_name || leaf[1])) {
            e->fts_namelen = strlen(leaf + 1);
            memmove(e->fts_name, leaf + 1, e->fts_namelen + 1);
        }
        f->fts_dev = e->fts_dev;
    } else if (e->fts_instr == FTS_FOLLOW) {
        e->fts_instr = FTS_NOINSTR;
        classify(e, AT_FDCWD, e->fts_accpath, 1);
    }
    return e;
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
    int instruction = p->fts_instr;
    p->fts_instr = FTS_NOINSTR;
    if (instruction == FTS_AGAIN ||
        (instruction == FTS_FOLLOW && (p->fts_info == FTS_SL || p->fts_info == FTS_SLNONE))) {
        if (instruction == FTS_AGAIN)
            discard_children(f);
        classify(p, AT_FDCWD, p->fts_accpath, instruction == FTS_FOLLOW || (f->fts_options & FTS_LOGICAL));
        if (!p->fts_level)
            f->fts_dev = p->fts_dev;
        return p;
    }
    if (p->fts_info == FTS_D) {
        FTSENT *child = NULL;
        if (instruction == FTS_SKIP || ((f->fts_options & FTS_XDEV) && p->fts_dev != f->fts_dev)) {
            discard_children(f);
        } else {
            if (f->fts_options & FTS_NAMEONLY)
                discard_children(f);
            child = f->fts_child;
            f->fts_child = NULL;
            if (!child)
                child = discover(f, p, DESCENT);
            if (w->stopped)
                return NULL;
        }
        if (child)
            return visit(f, child);
        if (p->fts_info == FTS_D)
            p->fts_info = FTS_DP;
        return p;
    }
    FTSENT *next = p->fts_link, *parent = p->fts_parent;
    if (p != &w->init)
        drop(f, p);
    /* The first child and each root are visited with their instruction.
     * Passing a completed child retires marked siblings without a visit. */
    while (parent != &w->parent && next && next->fts_instr == FTS_SKIP) {
        FTSENT *skipped = next;
        next = next->fts_link;
        drop(f, skipped);
    }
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
    FTSENT *p = f->fts_cur;
    if (!p || (f->fts_options & FTS_STOP))
        return NULL;
    if (p->fts_info == FTS_INIT)
        return p->fts_link;
    if (p->fts_info != FTS_D) {
        errno = 0;
        return NULL;
    }
    discard_children(f);
    f->fts_child = discover(f, p, instruction == FTS_NAMEONLY ? NAMES : FULL);
    if (f->fts_child && instruction == FTS_NAMEONLY)
        f->fts_options |= FTS_NAMEONLY;
    return f->fts_child;
}

int fts_set(FTS *f, FTSENT *e, int instruction)
{
    if (!f || !e || instruction < 0 || instruction > FTS_SKIP) {
        errno = EINVAL;
        return 1;
    }
    int pending = f->fts_child && !(f->fts_options & FTS_NAMEONLY) && e->fts_parent == f->fts_cur;
    struct walk *w = (struct walk *)f;
    int root = f->fts_cur == &w->init && e->fts_parent == &w->parent;
    if (e == &w->init || (e != f->fts_cur && !root && !pending)) {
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
    discard_children(f);
    if (p == &w->init)
        p = p->fts_link;
    while (p && p != &w->parent) {
        FTSENT *parent = p->fts_parent;
        drop_list(f, p);
        p = parent;
    }
    free(f->fts_path);
    free(w);
    return 0;
}
