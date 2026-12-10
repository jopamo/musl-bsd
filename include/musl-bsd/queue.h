#ifndef MUSL_BSD_NATIVE_QUEUE_H
#define MUSL_BSD_NATIVE_QUEUE_H

#include <stddef.h>

#ifdef SLIST_HEAD
#error "select only one SLIST provider"
#endif

#define SLIST_HEAD(name, type) struct name { struct type *slh_first; }
#define SLIST_ENTRY(type) struct { struct type *sle_next; }
#define SLIST_HEAD_INITIALIZER(head) { NULL }
#define SLIST_END(head) NULL
#define SLIST_FIRST(head) ((head)->slh_first)
#define SLIST_NEXT(node, field) ((node)->field.sle_next)
#define SLIST_EMPTY(head) (SLIST_FIRST(head) == NULL)
#define SLIST_INIT(head) ((void)(SLIST_FIRST(head) = NULL))

#define SLIST_FOREACH(cur, head, field) \
    for ((cur) = SLIST_FIRST(head); (cur) != NULL; (cur) = SLIST_NEXT(cur, field))
#define SLIST_FOREACH_SAFE(cur, head, field, saved) \
    for ((cur) = SLIST_FIRST(head); \
         (cur) != NULL && ((saved) = SLIST_NEXT(cur, field), 1); (cur) = (saved))

/* A head's first pointer and a member's next pointer are both link slots. */
#define MUSL_BSD_SLIST_INSERT(slot, node, field) do { \
    __typeof__(&(slot)) __mb_slot = &(slot); \
    __typeof__(slot) __mb_new = (node); \
    SLIST_NEXT(__mb_new, field) = *__mb_slot; \
    *__mb_slot = __mb_new; \
} while (0)
#define SLIST_INSERT_HEAD(head, node, field) \
    MUSL_BSD_SLIST_INSERT(SLIST_FIRST(head), node, field)
#define SLIST_INSERT_AFTER(prev, node, field) \
    MUSL_BSD_SLIST_INSERT(SLIST_NEXT(prev, field), node, field)

#define MUSL_BSD_SLIST_UNLINK(slot, field) do { \
    __typeof__(&(slot)) __mb_slot = &(slot); \
    *__mb_slot = SLIST_NEXT(*__mb_slot, field); \
} while (0)
#define SLIST_REMOVE_HEAD(head, field) MUSL_BSD_SLIST_UNLINK(SLIST_FIRST(head), field)
#define SLIST_REMOVE_AFTER(prev, field) MUSL_BSD_SLIST_UNLINK(SLIST_NEXT(prev, field), field)

#ifndef _Q_INVALIDATE
#define _Q_INVALIDATE(link) ((void)0)
#endif

/* The target must be a member. Walk slots, not predecessors: removal of
   the first member then needs neither a separate search nor a special case. */
#define SLIST_REMOVE(head, node, type, field) do { \
    struct type **__mb_slot = &SLIST_FIRST(head); \
    const struct type *__mb_target = (node); \
    while (*__mb_slot != __mb_target) \
        __mb_slot = &SLIST_NEXT(*__mb_slot, field); \
    struct type *__mb_old = *__mb_slot; \
    *__mb_slot = SLIST_NEXT(__mb_old, field); \
    _Q_INVALIDATE(SLIST_NEXT(__mb_old, field)); \
} while (0)

#endif
