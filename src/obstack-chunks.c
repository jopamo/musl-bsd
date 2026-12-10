#include <musl-bsd/obstack.h>
#include <stdio.h>

int obstack_exit_failure = EXIT_FAILURE;
static void exhausted(void)
{
    fputs("obstack: memory exhausted\n", stderr);
    exit(obstack_exit_failure);
}
void (*obstack_alloc_failed_handler)(void) = exhausted;

static void fail(int reason)
{
    errno = reason;
    obstack_alloc_failed_handler();
    abort();
}

/* No pointer difference, size hint or worst-case alignment padding may
   exceed the representable length of a single allocation. */
static size_t sum(size_t a, size_t b)
{
    if (a > (size_t)PTRDIFF_MAX || b > (size_t)PTRDIFF_MAX - a)
        fail(EOVERFLOW);
    return a + b;
}

static size_t overhead(size_t mask, size_t base)
{
    if (mask & (mask + 1))
        fail(EINVAL);
    return sum(base, mask);
}

static struct _obstack_chunk *acquire(const struct obstack *h, size_t n)
{
    if (n < h->chunk_size)
        n = h->chunk_size;
    if (n > (size_t)PTRDIFF_MAX)
        fail(EOVERFLOW);
    struct _obstack_chunk *c = h->use_extra_arg ? h->chunkfun.extra(h->extra_arg, n) : h->chunkfun.plain(n);
    if (!c) {
        obstack_alloc_failed_handler();
        abort();
    }
    c->limit = (char *)c + n;
    return c;
}

static void release(const struct obstack *h, struct _obstack_chunk *c)
{
    if (h->use_extra_arg)
        h->freefun.extra(h->extra_arg, c);
    else
        h->freefun.plain(c);
}

static char *start(struct _obstack_chunk *c, size_t mask)
{
    char *p = (char *)c + offsetof(struct _obstack_chunk, contents);
    return p + (-(uintptr_t)p & mask);
}

static int begin(struct obstack *out, struct obstack *init, size_t size, size_t alignment)
{
    union natural {
        uintmax_t i;
        long double d;
        void *p;
    };
    struct aligned {
        char c;
        union natural member;
    };
    if (!alignment)
        alignment = offsetof(struct aligned, member);
    init->alignment_mask = alignment - 1;
    size_t minimum = overhead(init->alignment_mask, sizeof(struct _obstack_chunk));
    if (!size) {
        size_t unit = sizeof(union natural);
        size = 4096 - ((12 + unit - 1) / unit + (4 + unit - 1) / unit) * unit;
    }
    init->chunk_size = size < minimum ? minimum : size;
    init->chunk = acquire(init, init->chunk_size);
    init->chunk->prev = NULL;
    init->chunk_limit = init->chunk->limit;
    init->next_free = init->object_base = start(init->chunk, init->alignment_mask);
    *out = *init;
    return 1;
}

int _obstack_begin(struct obstack *h, size_t size, size_t alignment, void *(*alloc)(size_t), void (*drop)(void *))
{
    struct obstack init = {.chunkfun.plain = alloc, .freefun.plain = drop};
    return begin(h, &init, size, alignment);
}

int _obstack_begin_1(struct obstack *h, size_t size, size_t alignment, void *(*alloc)(void *, size_t),
                     void (*drop)(void *, void *), void *arg)
{
    struct obstack init = {.use_extra_arg = 1, .extra_arg = arg, .chunkfun.extra = alloc, .freefun.extra = drop};
    return begin(h, &init, size, alignment);
}

void _obstack_newchunk(struct obstack *h, size_t wanted)
{
    size_t prefix = obstack_object_size(h);
    size_t minimum = sum(prefix, wanted);
    size_t headroom = sizeof(struct _obstack_chunk) > 100 ? sizeof(struct _obstack_chunk) : 100;
    size_t capacity = sum(sum(minimum, overhead(h->alignment_mask, headroom)), prefix / 8);
    struct _obstack_chunk *next = acquire(h, capacity);
    char *base = start(next, h->alignment_mask);
    memcpy(base, h->object_base, prefix);

    struct _obstack_chunk *old = h->chunk;
    int retire = !h->maybe_empty_object;
    next->prev = retire ? old->prev : old;
    h->chunk = next;
    h->chunk_limit = next->limit;
    h->object_base = base;
    h->next_free = base + prefix;
    h->maybe_empty_object = h->alloc_failed = 0;
    if (retire)
        release(h, old);
}

void _obstack_free(struct obstack *h, void *mark)
{
    struct _obstack_chunk *old = h->chunk, *keep = NULL;
    if (!old)
        return;
    if (mark) {
        uintptr_t addr = (uintptr_t)mark;
        for (keep = old; keep; keep = keep->prev) {
            if (addr >= (uintptr_t)keep->contents && addr <= (uintptr_t)keep->limit)
                break;
        }
        if (!keep)
            abort();
    }
    h->chunk = keep;
    h->chunk_limit = keep ? keep->limit : NULL;
    h->next_free = h->object_base = mark;
    h->maybe_empty_object = 1;
    h->alloc_failed = 0;
    while (old != keep) {
        struct _obstack_chunk *prev = old->prev;
        release(h, old);
        old = prev;
    }
}

size_t _obstack_memory_used(struct obstack *h)
{
    size_t bytes = 0;
    for (struct _obstack_chunk *c = h->chunk; c; c = c->prev)
        bytes += (size_t)(c->limit - (char *)c);
    return bytes;
}
size_t obstack_calculate_object_size(struct obstack *h)
{
    return obstack_object_size(h);
}
