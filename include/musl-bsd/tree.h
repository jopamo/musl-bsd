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

#define RB_HEAD(name, type) struct name { struct type *rbh_root; }
#define RB_ENTRY(type) struct { struct type *rbe_left, *rbe_right, *rbe_parent; int rbe_color; }
#define RB_ROOT(head) ((head)->rbh_root)
#define RB_LEFT(node, field) ((node)->field.rbe_left)
#define RB_RIGHT(node, field) ((node)->field.rbe_right)
#define RB_PARENT(node, field) ((node)->field.rbe_parent)
#define RB_COLOR(node, field) ((node)->field.rbe_color)
#define RB_BLACK 0
#define RB_RED 1
#define RB_INITIALIZER(head) { NULL }
#define RB_INIT(head) ((void)(RB_ROOT(head) = NULL))
#define RB_EMPTY(head) (RB_ROOT(head) == NULL)
#define RB_SET(node, parent, field) do { \
    __typeof__(&(node)->field) __mb_link = &(node)->field; \
    __mb_link->rbe_parent = (parent); \
    __mb_link->rbe_left = __mb_link->rbe_right = NULL; \
    __mb_link->rbe_color = RB_RED; \
} while (0)
#define RB_SET_BLACKRED(black, red, field) do { \
    RB_COLOR(black, field) = RB_BLACK; \
    RB_COLOR(red, field) = RB_RED; \
} while (0)
#ifndef RB_AUGMENT
#define RB_AUGMENT(node) ((void)0)
#define MUSL_BSD_RB_UPDATE_PATH(n, f) ((void)0)
#else
#define MUSL_BSD_RB_UPDATE_PATH(n, f) do { \
    for (__typeof__(n) __mb_up = (n); __mb_up; __mb_up = RB_PARENT(__mb_up, f)) RB_AUGMENT(__mb_up); \
} while (0)
#endif

#define MUSL_BSD_RB_SLOT(n, f, right) ((right) ? &RB_RIGHT(n, f) : &RB_LEFT(n, f))
#define MUSL_BSD_RB_RED(n, f) ((n) != NULL && RB_COLOR(n, f) == RB_RED)
#define MUSL_BSD_RB_IN(h, n, p, f) ((p) ? MUSL_BSD_RB_SLOT(p, f, RB_RIGHT(p, f) == (n)) : &RB_ROOT(h))
/* The incoming slot belongs to the parent or to the head. Reconnect all
   links before calling a hook, then refresh summaries from children up. */
#define MUSL_BSD_RB_TURN(head, node, out, f, right) do { \
    __typeof__(&*(head)) __mb_h = (head); \
    __typeof__(RB_ROOT(__mb_h)) __mb_n = (node), __mb_p = RB_PARENT(__mb_n, f); \
    __typeof__(&RB_ROOT(__mb_h)) __mb_down = MUSL_BSD_RB_SLOT(__mb_n, f, right); \
    __typeof__(RB_ROOT(__mb_h)) __mb_top = *__mb_down; \
    __typeof__(__mb_down) __mb_back = MUSL_BSD_RB_SLOT(__mb_top, f, !(right)); \
    *MUSL_BSD_RB_IN(__mb_h, __mb_n, __mb_p, f) = __mb_top; \
    RB_PARENT(__mb_top, f) = __mb_p; \
    if ((*__mb_down = *__mb_back) != NULL) RB_PARENT(*__mb_down, f) = __mb_n; \
    *__mb_back = __mb_n; \
    RB_PARENT(__mb_n, f) = __mb_top; \
    (out) = __mb_top; \
    RB_AUGMENT(__mb_n); \
    RB_AUGMENT(__mb_top); \
    if (__mb_p) RB_AUGMENT(__mb_p); \
} while (0)
#define RB_ROTATE_LEFT(head, node, tmp, field) MUSL_BSD_RB_TURN(head, node, tmp, field, 1)
#define RB_ROTATE_RIGHT(head, node, tmp, field) MUSL_BSD_RB_TURN(head, node, tmp, field, 0)

#define RB_PROTOTYPE_INTERNAL(name, type, field, cmp, attr) \
    attr void name##_RB_INSERT_COLOR(struct name *, struct type *); \
    attr void name##_RB_REMOVE_COLOR(struct name *, struct type *, struct type *); \
    attr struct type *name##_RB_INSERT(struct name *, struct type *); \
    attr struct type *name##_RB_REMOVE(struct name *, struct type *); \
    attr struct type *name##_RB_FIND(struct name *, struct type *); \
    attr struct type *name##_RB_NFIND(struct name *, struct type *); \
    attr struct type *name##_RB_NEXT(struct type *); \
    attr struct type *name##_RB_PREV(struct type *); \
    attr struct type *name##_RB_MINMAX(struct name *, int);
#define RB_PROTOTYPE(name, type, field, cmp) RB_PROTOTYPE_INTERNAL(name, type, field, cmp, )
#define RB_PROTOTYPE_STATIC(name, type, field, cmp) \
    RB_PROTOTYPE_INTERNAL(name, type, field, cmp, static __attribute__((__unused__)))

/* Direction selects a child slot, so each repair case has one body for
   both orientations. A null child is black. A black-height deficit below
   a non-root node implies that its sibling exists. */
#define MUSL_BSD_RB_BALANCE(name, type, f, attr) \
    static struct type *name##_mb_turn(struct name *__h, struct type *__n, int __right) { \
        struct type *__top; \
        MUSL_BSD_RB_TURN(__h, __n, __top, f, __right); \
        return __top; \
    } \
    attr void name##_RB_INSERT_COLOR(struct name *__h, struct type *__n) { \
        struct type *__p; \
        while ((__p = RB_PARENT(__n, f)) != NULL && RB_COLOR(__p, f) == RB_RED) { \
            struct type *__g = RB_PARENT(__p, f); \
            int __side = __p == RB_RIGHT(__g, f); \
            struct type *__uncle = *MUSL_BSD_RB_SLOT(__g, f, !__side); \
            if (MUSL_BSD_RB_RED(__uncle, f)) { \
                RB_COLOR(__p, f) = RB_COLOR(__uncle, f) = RB_BLACK; \
                RB_COLOR(__g, f) = RB_RED; \
                __n = __g; \
            } else { \
                if (__n != *MUSL_BSD_RB_SLOT(__p, f, __side)) \
                    __p = name##_mb_turn(__h, __p, !__side); \
                RB_SET_BLACKRED(__p, __g, f); \
                name##_mb_turn(__h, __g, __side); \
                break; \
            } \
        } \
        RB_COLOR(RB_ROOT(__h), f) = RB_BLACK; \
    } \
    attr void name##_RB_REMOVE_COLOR(struct name *__h, struct type *__p, struct type *__n) { \
        while (__n != RB_ROOT(__h) && !MUSL_BSD_RB_RED(__n, f)) { \
            int __side = __n == RB_LEFT(__p, f); /* side of the sibling */ \
            struct type *__s = *MUSL_BSD_RB_SLOT(__p, f, __side); \
            if (RB_COLOR(__s, f) == RB_RED) { \
                RB_SET_BLACKRED(__s, __p, f); \
                name##_mb_turn(__h, __p, __side); \
                __s = *MUSL_BSD_RB_SLOT(__p, f, __side); \
            } \
            struct type *__far = *MUSL_BSD_RB_SLOT(__s, f, __side); \
            if (!MUSL_BSD_RB_RED(__far, f)) { \
                struct type *__near = *MUSL_BSD_RB_SLOT(__s, f, !__side); \
                if (!MUSL_BSD_RB_RED(__near, f)) { \
                    RB_COLOR(__s, f) = RB_RED; \
                    __n = __p; \
                    __p = RB_PARENT(__n, f); \
                    continue; \
                } \
                RB_SET_BLACKRED(__near, __s, f); \
                __far = __s; \
                __s = name##_mb_turn(__h, __s, !__side); \
            } \
            RB_COLOR(__s, f) = RB_COLOR(__p, f); \
            RB_COLOR(__p, f) = RB_COLOR(__far, f) = RB_BLACK; \
            name##_mb_turn(__h, __p, __side); \
            return; \
        } \
        if (__n) RB_COLOR(__n, f) = RB_BLACK; \
    }

#define MUSL_BSD_RB_EDIT(name, type, f, cmp, attr) \
    attr struct type *name##_RB_INSERT(struct name *__h, struct type *__n) { \
        struct type **__slot = &RB_ROOT(__h), *__p = NULL; \
        while (*__slot) { \
            __p = *__slot; \
            int __ord = (cmp)(__n, __p); \
            if (!__ord) return __p; \
            __slot = MUSL_BSD_RB_SLOT(__p, f, __ord > 0); \
        } \
        RB_SET(__n, __p, f); \
        *__slot = __n; \
        MUSL_BSD_RB_UPDATE_PATH(__n, f); \
        name##_RB_INSERT_COLOR(__h, __n); \
        return NULL; \
    } \
    attr struct type *name##_RB_REMOVE(struct name *__h, struct type *__old) { \
        struct type *__cut = __old; \
        if (RB_LEFT(__old, f) && RB_RIGHT(__old, f)) { \
            __cut = RB_RIGHT(__old, f); \
            while (RB_LEFT(__cut, f)) __cut = RB_LEFT(__cut, f); \
        } \
        int __color = RB_COLOR(__cut, f); \
        struct type *__p = RB_PARENT(__cut, f); \
        struct type *__child = RB_LEFT(__cut, f) ? RB_LEFT(__cut, f) : RB_RIGHT(__cut, f); \
        *MUSL_BSD_RB_IN(__h, __cut, __p, f) = __child; \
        if (__child) RB_PARENT(__child, f) = __p; \
        if (__cut != __old) { \
            /* Move the successor's linkage, not its payload or other entries. */ \
            struct type *__up = RB_PARENT(__old, f); \
            *MUSL_BSD_RB_IN(__h, __old, __up, f) = __cut; \
            __cut->f = __old->f; \
            RB_PARENT(RB_LEFT(__cut, f), f) = __cut; \
            if (RB_RIGHT(__cut, f)) RB_PARENT(RB_RIGHT(__cut, f), f) = __cut; \
            if (__p == __old) __p = __cut; \
        } \
        MUSL_BSD_RB_UPDATE_PATH(__p, f); \
        if (__color == RB_BLACK) name##_RB_REMOVE_COLOR(__h, __p, __child); \
        return __old; \
    }

#define MUSL_BSD_RB_QUERY(name, type, f, cmp, attr) \
    static struct type *name##_mb_lookup(struct name *__h, struct type *__key, int __bound) { \
        struct type *__n = RB_ROOT(__h), *__best = NULL; \
        while (__n) { \
            int __ord = (cmp)(__key, __n); \
            if (!__ord) return __n; \
            if (__bound && __ord < 0) __best = __n; \
            __n = *MUSL_BSD_RB_SLOT(__n, f, __ord > 0); \
        } \
        return __best; \
    } \
    attr struct type *name##_RB_FIND(struct name *__h, struct type *__key) { \
        return name##_mb_lookup(__h, __key, 0); \
    } \
    attr struct type *name##_RB_NFIND(struct name *__h, struct type *__key) { \
        return name##_mb_lookup(__h, __key, 1); \
    } \
    static struct type *name##_mb_edge(struct type *__n, int __right) { \
        if (__n) while (*MUSL_BSD_RB_SLOT(__n, f, __right)) __n = *MUSL_BSD_RB_SLOT(__n, f, __right); \
        return __n; \
    } \
    attr struct type *name##_RB_MINMAX(struct name *__h, int __dir) { \
        return name##_mb_edge(RB_ROOT(__h), __dir >= 0); \
    } \
    static struct type *name##_mb_adjacent(struct type *__n, int __right) { \
        struct type *__p = *MUSL_BSD_RB_SLOT(__n, f, __right); \
        if (__p) return name##_mb_edge(__p, !__right); \
        while ((__p = RB_PARENT(__n, f)) != NULL && *MUSL_BSD_RB_SLOT(__p, f, __right) == __n) __n = __p; \
        return __p; \
    } \
    attr struct type *name##_RB_NEXT(struct type *__n) { return name##_mb_adjacent(__n, 1); } \
    attr struct type *name##_RB_PREV(struct type *__n) { return name##_mb_adjacent(__n, 0); }

#define RB_GENERATE_INTERNAL(name, type, field, cmp, attr) \
    MUSL_BSD_RB_BALANCE(name, type, field, attr) \
    MUSL_BSD_RB_EDIT(name, type, field, cmp, attr) \
    MUSL_BSD_RB_QUERY(name, type, field, cmp, attr)
#define RB_GENERATE(name, type, field, cmp) RB_GENERATE_INTERNAL(name, type, field, cmp, )
#define RB_GENERATE_STATIC(name, type, field, cmp) \
    RB_GENERATE_INTERNAL(name, type, field, cmp, static __attribute__((__unused__)))
#define RB_NEGINF (-1)
#define RB_INF 1
#define RB_INSERT(name, head, node) name##_RB_INSERT(head, node)
#define RB_REMOVE(name, head, node) name##_RB_REMOVE(head, node)
#define RB_FIND(name, head, key) name##_RB_FIND(head, key)
#define RB_NFIND(name, head, key) name##_RB_NFIND(head, key)
#define RB_MIN(name, head) name##_RB_MINMAX(head, RB_NEGINF)
#define RB_MAX(name, head) name##_RB_MINMAX(head, RB_INF)
#define RB_NEXT(name, head, node) name##_RB_NEXT(node)
#define RB_PREV(name, head, node) name##_RB_PREV(node)
#define MUSL_BSD_RB_ITER(cur, first, next) for ((cur) = (first); (cur) != NULL; (cur) = (next))
#define MUSL_BSD_RB_SAFE(cur, first, next, saved) \
    for ((cur) = (first); (cur) != NULL && ((saved) = (next), 1); (cur) = (saved))
#define RB_FOREACH(cur, name, head) MUSL_BSD_RB_ITER(cur, RB_MIN(name, head), name##_RB_NEXT(cur))
#define RB_FOREACH_REVERSE(cur, name, head) MUSL_BSD_RB_ITER(cur, RB_MAX(name, head), name##_RB_PREV(cur))
#define RB_FOREACH_SAFE(cur, name, head, saved) MUSL_BSD_RB_SAFE(cur, RB_MIN(name, head), name##_RB_NEXT(cur), saved)
#define RB_FOREACH_REVERSE_SAFE(cur, name, head, saved) \
    MUSL_BSD_RB_SAFE(cur, RB_MAX(name, head), name##_RB_PREV(cur), saved)

#endif
