#ifndef MUSL_BSD_NATIVE_QUEUE_H
#define MUSL_BSD_NATIVE_QUEUE_H

#include <stddef.h>
#include <stdint.h>

#if defined(SLIST_HEAD) || defined(LIST_HEAD) || defined(SIMPLEQ_HEAD) || defined(STAILQ_HEAD)
#error "select only one queue provider"
#endif

#define SLIST_HEAD(name, type) struct name { struct type *slh_first; }
#define SLIST_ENTRY(type) struct { struct type *sle_next; }
#define SLIST_HEAD_INITIALIZER(head) { NULL }
#define SLIST_END(head) NULL
#define SLIST_FIRST(head) ((head)->slh_first)
#define SLIST_NEXT(node, field) ((node)->field.sle_next)
#define SLIST_EMPTY(head) (SLIST_FIRST(head) == NULL)
#define SLIST_INIT(head) ((void)(SLIST_FIRST(head) = NULL))

#define MUSL_BSD_QUEUE_FOREACH(cur, first, next) \
    for ((cur) = (first); (cur) != NULL; (cur) = (next))
#define MUSL_BSD_QUEUE_FOREACH_SAFE(cur, first, next, saved) \
    for ((cur) = (first); (cur) != NULL && ((saved) = (next), 1); (cur) = (saved))
#define SLIST_FOREACH(cur, head, field) \
    MUSL_BSD_QUEUE_FOREACH(cur, SLIST_FIRST(head), SLIST_NEXT(cur, field))
#define SLIST_FOREACH_SAFE(cur, head, field, saved) \
    MUSL_BSD_QUEUE_FOREACH_SAFE(cur, SLIST_FIRST(head), SLIST_NEXT(cur, field), saved)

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

#define LIST_HEAD(name, type) struct name { struct type *lh_first; }
#define LIST_ENTRY(type) struct { struct type *le_next; struct type **le_prev; }
#define LIST_HEAD_INITIALIZER(head) { NULL }
#define LIST_END(head) NULL
#define LIST_FIRST(head) ((head)->lh_first)
#define LIST_NEXT(node, field) ((node)->field.le_next)
#define LIST_EMPTY(head) (LIST_FIRST(head) == NULL)
#define LIST_INIT(head) ((void)(LIST_FIRST(head) = NULL))
#define LIST_FOREACH(cur, head, field) \
    MUSL_BSD_QUEUE_FOREACH(cur, LIST_FIRST(head), LIST_NEXT(cur, field))
#define LIST_FOREACH_SAFE(cur, head, field, saved) \
    MUSL_BSD_QUEUE_FOREACH_SAFE(cur, LIST_FIRST(head), LIST_NEXT(cur, field), saved)

/* Publish a member between an incoming slot and a successor. Arguments
   here use only captured pointers, including when replacing the first node. */
#define MUSL_BSD_LIST_LINK(slot, member, successor, field) do { \
    (member)->field.le_prev = (slot); \
    LIST_NEXT(member, field) = (successor); \
    if (LIST_NEXT(member, field) != NULL) \
        LIST_NEXT(member, field)->field.le_prev = &LIST_NEXT(member, field); \
    *(slot) = (member); \
} while (0)
#define MUSL_BSD_LIST_INSERT(slot, node, field) do { \
    __typeof__(&(slot)) __mb_slot = &(slot); \
    __typeof__(slot) __mb_new = (node); \
    MUSL_BSD_LIST_LINK(__mb_slot, __mb_new, *__mb_slot, field); \
} while (0)
#define LIST_INSERT_HEAD(head, node, field) \
    MUSL_BSD_LIST_INSERT(LIST_FIRST(head), node, field)
#define LIST_INSERT_AFTER(prev, node, field) \
    MUSL_BSD_LIST_INSERT(LIST_NEXT(prev, field), node, field)
#define LIST_INSERT_BEFORE(next, node, field) \
    MUSL_BSD_LIST_INSERT(*(next)->field.le_prev, node, field)

#define MUSL_BSD_LIST_INVALIDATE(entry) do { \
    _Q_INVALIDATE((entry)->le_prev); \
    _Q_INVALIDATE((entry)->le_next); \
} while (0)
#define LIST_REMOVE(node, field) do { \
    __typeof__(&(node)->field) __mb_entry = &(node)->field; \
    if (__mb_entry->le_next != NULL) \
        __mb_entry->le_next->field.le_prev = __mb_entry->le_prev; \
    *__mb_entry->le_prev = __mb_entry->le_next; \
    MUSL_BSD_LIST_INVALIDATE(__mb_entry); \
} while (0)
#define LIST_REPLACE(old, node, field) do { \
    __typeof__(&(old)->field) __mb_entry = &(old)->field; \
    __typeof__(__mb_entry->le_next) __mb_new = (node); \
    MUSL_BSD_LIST_LINK(__mb_entry->le_prev, __mb_new, __mb_entry->le_next, field); \
    MUSL_BSD_LIST_INVALIDATE(__mb_entry); \
} while (0)

#define MUSL_BSD_FIFO_INIT(head, first, last) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    __mb_q->first = NULL; \
    __mb_q->last = &__mb_q->first; \
} while (0)

/* The tail slot is the unique link containing NULL, even in an empty
   queue. Only a splice at the end changes the address of that slot. */
#define MUSL_BSD_FIFO_INSERT(q, slot, node, field, last, next) do { \
    __typeof__((q)->last) __mb_slot = (slot); \
    __typeof__(*__mb_slot) __mb_new = (node); \
    __mb_new->field.next = *__mb_slot; \
    *__mb_slot = __mb_new; \
    if (__mb_new->field.next == NULL) \
        (q)->last = &__mb_new->field.next; \
} while (0)
#define MUSL_BSD_FIFO_INSERT_HEAD(head, node, field, first, last, next) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    MUSL_BSD_FIFO_INSERT(__mb_q, &__mb_q->first, node, field, last, next); \
} while (0)
#define MUSL_BSD_FIFO_INSERT_AFTER(head, prev, node, field, last, next) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    MUSL_BSD_FIFO_INSERT(__mb_q, &(prev)->field.next, node, field, last, next); \
} while (0)
#define MUSL_BSD_FIFO_INSERT_TAIL(head, node, field, first, last, next) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    __typeof__(__mb_q->first) __mb_new = (node); \
    __mb_new->field.next = NULL; \
    *__mb_q->last = __mb_new; \
    __mb_q->last = &__mb_new->field.next; \
} while (0)
#define MUSL_BSD_FIFO_UNLINK(q, slot, field, last, next) do { \
    __typeof__((q)->last) __mb_slot = (slot); \
    *__mb_slot = (*__mb_slot)->field.next; \
    if (*__mb_slot == NULL) (q)->last = __mb_slot; \
} while (0)
#define MUSL_BSD_FIFO_REMOVE_HEAD(head, field, first, last, next) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    MUSL_BSD_FIFO_UNLINK(__mb_q, &__mb_q->first, field, last, next); \
} while (0)
#define MUSL_BSD_FIFO_REMOVE_AFTER(head, prev, field, last, next) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    MUSL_BSD_FIFO_UNLINK(__mb_q, &(prev)->field.next, field, last, next); \
} while (0)
#define MUSL_BSD_FIFO_CONCAT(dst, src, first, last) do { \
    __typeof__(&*(dst)) __mb_dst = (dst); \
    __typeof__(&*(src)) __mb_src = (src); \
    if (__mb_src->first != NULL) { \
        *__mb_dst->last = __mb_src->first; \
        __mb_dst->last = __mb_src->last; \
        MUSL_BSD_FIFO_INIT(__mb_src, first, last); \
    } \
} while (0)

#define SIMPLEQ_HEAD(name, type) struct name { struct type *sqh_first; struct type **sqh_last; }
#define SIMPLEQ_ENTRY(type) struct { struct type *sqe_next; }
#define SIMPLEQ_HEAD_INITIALIZER(head) { NULL, &(head).sqh_first }
#define SIMPLEQ_END(head) NULL
#define SIMPLEQ_FIRST(head) ((head)->sqh_first)
#define SIMPLEQ_NEXT(node, field) ((node)->field.sqe_next)
#define SIMPLEQ_EMPTY(head) (SIMPLEQ_FIRST(head) == NULL)
#define SIMPLEQ_FOREACH(cur, head, field) \
    MUSL_BSD_QUEUE_FOREACH(cur, SIMPLEQ_FIRST(head), SIMPLEQ_NEXT(cur, field))
#define SIMPLEQ_FOREACH_SAFE(cur, head, field, saved) \
    MUSL_BSD_QUEUE_FOREACH_SAFE(cur, SIMPLEQ_FIRST(head), SIMPLEQ_NEXT(cur, field), saved)
#define SIMPLEQ_INIT(head) \
    MUSL_BSD_FIFO_INIT(head, sqh_first, sqh_last)
#define SIMPLEQ_INSERT_HEAD(head, node, field) \
    MUSL_BSD_FIFO_INSERT_HEAD(head, node, field, sqh_first, sqh_last, sqe_next)
#define SIMPLEQ_INSERT_AFTER(head, prev, node, field) \
    MUSL_BSD_FIFO_INSERT_AFTER(head, prev, node, field, sqh_last, sqe_next)
#define SIMPLEQ_INSERT_TAIL(head, node, field) \
    MUSL_BSD_FIFO_INSERT_TAIL(head, node, field, sqh_first, sqh_last, sqe_next)
#define SIMPLEQ_REMOVE_HEAD(head, field) \
    MUSL_BSD_FIFO_REMOVE_HEAD(head, field, sqh_first, sqh_last, sqe_next)
#define SIMPLEQ_REMOVE_AFTER(head, prev, field) \
    MUSL_BSD_FIFO_REMOVE_AFTER(head, prev, field, sqh_last, sqe_next)
#define SIMPLEQ_CONCAT(dst, src) \
    MUSL_BSD_FIFO_CONCAT(dst, src, sqh_first, sqh_last)

#define STAILQ_HEAD(name, type) struct name { struct type *stqh_first; struct type **stqh_last; }
#define STAILQ_ENTRY(type) struct { struct type *stqe_next; }
#define STAILQ_HEAD_INITIALIZER(head) { NULL, &(head).stqh_first }
#define STAILQ_END(head) NULL
#define STAILQ_FIRST(head) ((head)->stqh_first)
#define STAILQ_NEXT(node, field) ((node)->field.stqe_next)
#define STAILQ_EMPTY(head) (STAILQ_FIRST(head) == NULL)
#define STAILQ_FOREACH(cur, head, field) \
    MUSL_BSD_QUEUE_FOREACH(cur, STAILQ_FIRST(head), STAILQ_NEXT(cur, field))
#define STAILQ_FOREACH_SAFE(cur, head, field, saved) \
    MUSL_BSD_QUEUE_FOREACH_SAFE(cur, STAILQ_FIRST(head), STAILQ_NEXT(cur, field), saved)
#define STAILQ_INIT(head) \
    MUSL_BSD_FIFO_INIT(head, stqh_first, stqh_last)
#define STAILQ_INSERT_HEAD(head, node, field) \
    MUSL_BSD_FIFO_INSERT_HEAD(head, node, field, stqh_first, stqh_last, stqe_next)
#define STAILQ_INSERT_AFTER(head, prev, node, field) \
    MUSL_BSD_FIFO_INSERT_AFTER(head, prev, node, field, stqh_last, stqe_next)
#define STAILQ_INSERT_TAIL(head, node, field) \
    MUSL_BSD_FIFO_INSERT_TAIL(head, node, field, stqh_first, stqh_last, stqe_next)
#define STAILQ_REMOVE_HEAD(head, field) \
    MUSL_BSD_FIFO_REMOVE_HEAD(head, field, stqh_first, stqh_last, stqe_next)
#define STAILQ_REMOVE_AFTER(head, prev, field) \
    MUSL_BSD_FIFO_REMOVE_AFTER(head, prev, field, stqh_last, stqe_next)
#define STAILQ_CONCAT(dst, src) \
    MUSL_BSD_FIFO_CONCAT(dst, src, stqh_first, stqh_last)

#define STAILQ_REMOVE(head, node, type, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    struct type **__mb_in = &__mb_q->stqh_first; \
    const struct type *__mb_target = (node); \
    while (*__mb_in != __mb_target) \
        __mb_in = &STAILQ_NEXT(*__mb_in, field); \
    MUSL_BSD_FIFO_UNLINK(__mb_q, __mb_in, field, stqh_last, stqe_next); \
} while (0)

/* On the supported flat-address ABI, a nonempty queue's last slot is
   inside its last node. An empty queue's slot is inside the head instead. */
#define STAILQ_LAST(head, type, field) __extension__ ({ \
    __typeof__(&*(head)) __mb_q = (head); \
    STAILQ_EMPTY(__mb_q) ? (struct type *)0 : \
        (struct type *)((uintptr_t)__mb_q->stqh_last - offsetof(struct type, field.stqe_next)); \
})

#endif
