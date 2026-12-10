#ifndef MUSL_BSD_NATIVE_TREE_H
#define MUSL_BSD_NATIVE_TREE_H

#include <stddef.h>

#if defined(SPLAY_HEAD) || defined(RB_HEAD) || defined(RBT_HEAD)
#error "select only one tree provider"
#endif

#define SPLAY_HEAD(name, type) struct name { struct type *sph_root; }
#define SPLAY_ENTRY(type) struct { struct type *spe_left, *spe_right; }
#define SPLAY_ROOT(head) ((head)->sph_root)
#define SPLAY_LEFT(node, field) ((node)->field.spe_left)
#define SPLAY_RIGHT(node, field) ((node)->field.spe_right)
#define SPLAY_INITIALIZER(head) { NULL }
#define SPLAY_INIT(head) ((void)(SPLAY_ROOT(head) = NULL))
#define SPLAY_EMPTY(head) (SPLAY_ROOT(head) == NULL)
#define SPLAY_NEGINF (-1)
#define SPLAY_INF 1

#define MUSL_BSD_SPLAY_SLOT(node, field, right) \
    ((right) ? &SPLAY_RIGHT(node, field) : &SPLAY_LEFT(node, field))
#define MUSL_BSD_SPLAY_TURN(slot, child, field, right) do { \
    __typeof__(slot) __mb_at = (slot); \
    __typeof__(*__mb_at) __mb_pivot = (child); \
    __typeof__(slot) __mb_inner = MUSL_BSD_SPLAY_SLOT(__mb_pivot, field, !(right)); \
    *MUSL_BSD_SPLAY_SLOT(*__mb_at, field, right) = *__mb_inner; \
    *__mb_inner = *__mb_at; \
    *__mb_at = __mb_pivot; \
} while (0)
#define SPLAY_ROTATE_LEFT(head, child, field) MUSL_BSD_SPLAY_TURN(&SPLAY_ROOT(head), child, field, 1)
#define SPLAY_ROTATE_RIGHT(head, child, field) MUSL_BSD_SPLAY_TURN(&SPLAY_ROOT(head), child, field, 0)
#define MUSL_BSD_SPLAY_LINK(head, cursor, field, side) do { \
    __typeof__(&SPLAY_ROOT(head)) __mb_at = &SPLAY_ROOT(head); \
    __typeof__(&(cursor)) __mb_end = &(cursor); \
    side(*__mb_end, field) = *__mb_at; \
    *__mb_end = *__mb_at; \
    *__mb_at = side(*__mb_end, field); \
} while (0)
#define SPLAY_LINKLEFT(head, cursor, field) MUSL_BSD_SPLAY_LINK(head, cursor, field, SPLAY_LEFT)
#define SPLAY_LINKRIGHT(head, cursor, field) MUSL_BSD_SPLAY_LINK(head, cursor, field, SPLAY_RIGHT)
#define SPLAY_ASSEMBLE(head, stub, left, right, field) do { \
    __typeof__(SPLAY_ROOT(head)) __mb_root = SPLAY_ROOT(head), __mb_stub = (stub); \
    SPLAY_RIGHT(left, field) = SPLAY_LEFT(__mb_root, field); \
    SPLAY_LEFT(right, field) = SPLAY_RIGHT(__mb_root, field); \
    SPLAY_LEFT(__mb_root, field) = SPLAY_RIGHT(__mb_stub, field); \
    SPLAY_RIGHT(__mb_root, field) = SPLAY_LEFT(__mb_stub, field); \
} while (0)

#define SPLAY_PROTOTYPE(name, type, field, cmp) \
    void name##_SPLAY(struct name *, struct type *); \
    void name##_SPLAY_MINMAX(struct name *, int); \
    struct type *name##_SPLAY_INSERT(struct name *, struct type *); \
    struct type *name##_SPLAY_REMOVE(struct name *, struct type *); \
    static inline __attribute__((__unused__)) struct type *name##_SPLAY_FIND(struct name *__h, struct type *__key) { \
        if (SPLAY_EMPTY(__h)) return NULL; \
        name##_SPLAY(__h, __key); \
        return (cmp)(__key, SPLAY_ROOT(__h)) == 0 ? SPLAY_ROOT(__h) : NULL; \
    } \
    static inline __attribute__((__unused__)) struct type *name##_SPLAY_NEXT(struct name *__h, struct type *__member) { \
        name##_SPLAY(__h, __member); \
        struct type *__n = SPLAY_RIGHT(__member, field); \
        if (__n) while (SPLAY_LEFT(__n, field)) __n = SPLAY_LEFT(__n, field); \
        return __n; \
    } \
    static inline __attribute__((__unused__)) struct type *name##_SPLAY_MIN_MAX(struct name *__h, int __dir) { \
        if (!SPLAY_EMPTY(__h)) name##_SPLAY_MINMAX(__h, __dir); \
        return SPLAY_ROOT(__h); \
    }

/* Partition around a moving root. Each end points to the unfilled child
   slot of its chain (or its local first pointer). No dummy user node is
   constructed. Return the final comparison for insert/remove. */
#define SPLAY_GENERATE(name, type, field, cmp) \
    static int name##_musl_bsd_partition(struct name *__h, struct type *__key, int __extreme) { \
        struct type *__root = SPLAY_ROOT(__h), *__chain[2] = { NULL, NULL }; \
        struct type **__end[2] = { &__chain[0], &__chain[1] }; \
        int __order = __extreme ? __extreme : (cmp)(__key, __root); \
        while (__order != 0) { \
            int __right = __order > 0; \
            struct type **__down = MUSL_BSD_SPLAY_SLOT(__root, field, __right); \
            struct type *__child = *__down; \
            if (!__child) break; \
            __order = __extreme ? __extreme : (cmp)(__key, __child); \
            if (__right ? __order > 0 : __order < 0) { \
                MUSL_BSD_SPLAY_TURN(&__root, __child, field, __right); \
                __down = MUSL_BSD_SPLAY_SLOT(__root, field, __right); \
                if (!*__down) break; \
                __order = __extreme ? __extreme : (cmp)(__key, *__down); \
            } \
            *__end[!__right] = __root; \
            __end[!__right] = __down; \
            __root = *__down; \
        } \
        *__end[0] = SPLAY_LEFT(__root, field); \
        *__end[1] = SPLAY_RIGHT(__root, field); \
        SPLAY_LEFT(__root, field) = __chain[0]; \
        SPLAY_RIGHT(__root, field) = __chain[1]; \
        SPLAY_ROOT(__h) = __root; \
        return __order; \
    } \
    void name##_SPLAY(struct name *__h, struct type *__key) { \
        name##_musl_bsd_partition(__h, __key, 0); \
    } \
    void name##_SPLAY_MINMAX(struct name *__h, int __dir) { \
        name##_musl_bsd_partition(__h, NULL, __dir); \
    } \
    struct type *name##_SPLAY_INSERT(struct name *__h, struct type *__n) { \
        if (SPLAY_EMPTY(__h)) { \
            SPLAY_LEFT(__n, field) = SPLAY_RIGHT(__n, field) = NULL; \
        } else { \
            int __order = name##_musl_bsd_partition(__h, __n, 0); \
            struct type *__root = SPLAY_ROOT(__h); \
            if (!__order) return __root; \
            struct type **__split = MUSL_BSD_SPLAY_SLOT(__root, field, __order > 0); \
            *MUSL_BSD_SPLAY_SLOT(__n, field, __order > 0) = *__split; \
            *__split = NULL; \
            *MUSL_BSD_SPLAY_SLOT(__n, field, __order < 0) = __root; \
        } \
        SPLAY_ROOT(__h) = __n; \
        return NULL; \
    } \
    struct type *name##_SPLAY_REMOVE(struct name *__h, struct type *__n) { \
        if (SPLAY_EMPTY(__h) || name##_musl_bsd_partition(__h, __n, 0) != 0) return NULL; \
        struct type *__old = SPLAY_ROOT(__h), *__suffix = SPLAY_RIGHT(__old, field); \
        if ((SPLAY_ROOT(__h) = SPLAY_LEFT(__old, field)) != NULL) { \
            name##_SPLAY_MINMAX(__h, SPLAY_INF); \
            SPLAY_RIGHT(SPLAY_ROOT(__h), field) = __suffix; \
        } else SPLAY_ROOT(__h) = __suffix; \
        return __n; \
    }

#define SPLAY_INSERT(name, head, node) name##_SPLAY_INSERT(head, node)
#define SPLAY_REMOVE(name, head, node) name##_SPLAY_REMOVE(head, node)
#define SPLAY_FIND(name, head, key) name##_SPLAY_FIND(head, key)
#define SPLAY_NEXT(name, head, node) name##_SPLAY_NEXT(head, node)
#define SPLAY_MIN(name, head) name##_SPLAY_MIN_MAX(head, SPLAY_NEGINF)
#define SPLAY_MAX(name, head) name##_SPLAY_MIN_MAX(head, SPLAY_INF)
#define SPLAY_FOREACH(cur, name, head) \
    for ((cur) = SPLAY_MIN(name, head); (cur) != NULL; (cur) = SPLAY_NEXT(name, head, cur))

#endif
