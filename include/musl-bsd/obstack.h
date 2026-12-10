#ifndef MUSL_BSD_NATIVE_OBSTACK_H
#define MUSL_BSD_NATIVE_OBSTACK_H

#include <errno.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(_OBSTACK_INTERFACE_VERSION) && _OBSTACK_INTERFACE_VERSION != 2
#error "only obstack interface version 2 is supported"
#endif
#define _OBSTACK_INTERFACE_VERSION 2
#define _OBSTACK_SIZE_T size_t
#define _CHUNK_SIZE_T size_t

struct _obstack_chunk {
    char *limit;
    struct _obstack_chunk *prev;
    char contents[4];
};

struct obstack {
    size_t chunk_size;
    struct _obstack_chunk *chunk;
    char *object_base, *next_free, *chunk_limit;
    union {
        size_t i;
        void *p;
    } temp;
    size_t alignment_mask;
    union {
        void *(*plain)(size_t);
        void *(*extra)(void *, size_t);
    } chunkfun;
    union {
        void (*plain)(void *);
        void (*extra)(void *, void *);
    } freefun;
    void *extra_arg;
    unsigned use_extra_arg : 1, maybe_empty_object : 1, alloc_failed : 1;
};

#ifdef __cplusplus
extern "C" {
#endif
extern void (*obstack_alloc_failed_handler)(void);
extern int obstack_exit_failure;
void *musl_bsd_obstack_alloc(size_t);
void musl_bsd_obstack_alloc_failure(size_t) __attribute__((__noreturn__));
void *xmalloc(size_t);
void xmalloc_failed(size_t);
int _obstack_begin(struct obstack *, size_t, size_t, void *(*)(size_t), void (*)(void *));
int _obstack_begin_1(struct obstack *, size_t, size_t, void *(*)(void *, size_t), void (*)(void *, void *), void *);
void _obstack_newchunk(struct obstack *, size_t);
void _obstack_free(struct obstack *, void *);
size_t _obstack_memory_used(struct obstack *);
size_t obstack_calculate_object_size(struct obstack *);
int obstack_vprintf(struct obstack *, const char *, va_list) __attribute__((__format__(__printf__, 2, 0)));
int obstack_printf(struct obstack *, const char *, ...) __attribute__((__format__(__printf__, 2, 3)));
#ifdef __cplusplus
}
#endif

#define obstack_specify_allocation _obstack_begin
#define obstack_specify_allocation_with_arg _obstack_begin_1
#ifndef obstack_chunk_alloc
#define obstack_chunk_alloc musl_bsd_obstack_alloc
#endif
#ifndef obstack_chunk_free
#define obstack_chunk_free free
#endif
#define obstack_begin(h, size) _obstack_begin((h), (size), 0, obstack_chunk_alloc, obstack_chunk_free)
#define obstack_init(h) obstack_begin((h), 0)
#define obstack_free(h, mark) _obstack_free((h), (void *)(mark))
#define obstack_memory_used _obstack_memory_used
#define obstack_base(h) ((void *)(h)->object_base)
#define obstack_next_free(h) ((void *)(h)->next_free)
#define obstack_chunk_size(h) ((h)->chunk_size)
#define obstack_alignment_mask(h) ((h)->alignment_mask)

#define obstack_room musl_bsd_obstack_room
#define obstack_object_size musl_bsd_obstack_object_size
#define obstack_make_room musl_bsd_obstack_make_room
#define obstack_blank musl_bsd_obstack_blank
#define obstack_grow musl_bsd_obstack_grow
#define obstack_grow0 musl_bsd_obstack_grow0
#define obstack_1grow musl_bsd_obstack_1grow
#define obstack_int_grow musl_bsd_obstack_int_grow
#define obstack_ptr_grow musl_bsd_obstack_ptr_grow
#define obstack_finish musl_bsd_obstack_finish
#define obstack_empty_p musl_bsd_obstack_empty_p
#define obstack_alloc musl_bsd_obstack_finish_blank
#define obstack_copy musl_bsd_obstack_copy
#define obstack_copy0 musl_bsd_obstack_copy0
/* No capacity check: reserve room before using either fast operation. */
#define obstack_1grow_fast(h, c) ((void)(*((h)->next_free++) = (c)))
#define obstack_blank_fast(h, n) ((h)->next_free += (n))

static inline size_t obstack_room(const struct obstack *h)
{
    return (size_t)(h->chunk_limit - h->next_free);
}
static inline size_t obstack_object_size(const struct obstack *h)
{
    return (size_t)(h->next_free - h->object_base);
}
static inline void obstack_make_room(struct obstack *h, size_t n)
{
    if (n > obstack_room(h))
        _obstack_newchunk(h, n);
}
static inline char *obstack_blank(struct obstack *h, size_t n)
{
    obstack_make_room(h, n);
    return h->next_free += n;
}
static inline void musl_bsd_obstack_append(struct obstack *h, const void *src, size_t n, size_t terminator)
{
    if (terminator && n == SIZE_MAX) {
        errno = EOVERFLOW;
        obstack_alloc_failed_handler();
        abort();
    }
    if (n + terminator > obstack_room(h)) {
        /* A span in the unfinished prefix moves with the prefix. */
        uintptr_t offset = (uintptr_t)src - (uintptr_t)h->object_base;
        size_t prefix = obstack_object_size(h);
        int moves = offset <= prefix && n <= prefix - offset;
        _obstack_newchunk(h, n + terminator);
        if (moves)
            src = h->object_base + offset;
    }
    if (n)
        memcpy(h->next_free, src, n);
    h->next_free += n;
    if (terminator)
        *h->next_free++ = 0;
}
static inline char *obstack_grow(struct obstack *h, const void *src, size_t n)
{
    musl_bsd_obstack_append(h, src, n, 0);
    return h->next_free;
}
static inline char obstack_grow0(struct obstack *h, const void *src, size_t n)
{
    musl_bsd_obstack_append(h, src, n, 1);
    return 0;
}
static inline char obstack_1grow(struct obstack *h, char c)
{
    obstack_make_room(h, 1);
    return *h->next_free++ = c;
}
static inline void obstack_int_grow(struct obstack *h, int value)
{
    obstack_grow(h, &value, sizeof(value));
}
static inline int obstack_ptr_grow(struct obstack *h, void *value)
{
    obstack_grow(h, &value, sizeof(value));
    return 0;
}
static inline void *obstack_finish(struct obstack *h)
{
    char *result = h->object_base;
    size_t room = obstack_room(h);
    size_t pad = -(uintptr_t)h->next_free & h->alignment_mask;
    h->next_free += pad < room ? pad : room;
    h->object_base = h->next_free;
    /* Pin this chunk even when the finished object has zero length. */
    h->maybe_empty_object = 1;
    return result;
}
static inline int obstack_empty_p(const struct obstack *h)
{
    uintptr_t start = (uintptr_t)h->chunk->contents;
    return !h->chunk->prev && (uintptr_t)h->next_free - start == (-start & h->alignment_mask);
}
static inline void *obstack_alloc(struct obstack *h, size_t n)
{
    obstack_blank(h, n);
    return obstack_finish(h);
}
static inline void *obstack_copy(struct obstack *h, const void *src, size_t n)
{
    obstack_grow(h, src, n);
    return obstack_finish(h);
}
static inline void *obstack_copy0(struct obstack *h, const void *src, size_t n)
{
    obstack_grow0(h, src, n);
    return obstack_finish(h);
}
#endif
