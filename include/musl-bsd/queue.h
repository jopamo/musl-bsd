#ifndef MUSL_BSD_NATIVE_QUEUE_H
#define MUSL_BSD_NATIVE_QUEUE_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#if defined(SLIST_HEAD) || defined(LIST_HEAD) || defined(SIMPLEQ_HEAD) || defined(STAILQ_HEAD) || \
    defined(TAILQ_HEAD) || defined(XSIMPLEQ_HEAD)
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

#ifdef __cplusplus
extern "C" {
#endif
int musl_bsd_xsimpleq_cookie(unsigned long *out);
#ifdef __cplusplus
}
#endif

#define XSIMPLEQ_HEAD(name, type) struct name { struct type *sqx_first; struct type **sqx_last; unsigned long sqx_cookie; }
#define XSIMPLEQ_ENTRY(type) struct { struct type *sqx_next; }
#define XSIMPLEQ_XOR(head, ptr) ((__typeof__(ptr))((uintptr_t)(ptr) ^ (head)->sqx_cookie))
#define XSIMPLEQ_END(head) ((__typeof__((head)->sqx_first))0)
#define XSIMPLEQ_FIRST(head) __extension__ ({ \
    __typeof__(&*(head)) __mb_firstq = (head); \
    XSIMPLEQ_XOR(__mb_firstq, __mb_firstq->sqx_first); \
})
#define XSIMPLEQ_EMPTY(head) (XSIMPLEQ_FIRST(head) == NULL)
#define XSIMPLEQ_NEXT(head, node, field) XSIMPLEQ_XOR(head, (node)->field.sqx_next)
#define XSIMPLEQ_FOREACH(cur, head, field) \
    MUSL_BSD_QUEUE_FOREACH(cur, XSIMPLEQ_FIRST(head), XSIMPLEQ_NEXT(head, cur, field))
#define XSIMPLEQ_FOREACH_SAFE(cur, head, field, saved) \
    MUSL_BSD_QUEUE_FOREACH_SAFE(cur, XSIMPLEQ_FIRST(head), XSIMPLEQ_NEXT(head, cur, field), saved)

/* getentropy may modify part of its buffer on error. Never give it the
   head itself. The void initializer has no channel for a recoverable error. */
#define MUSL_BSD_XSIMPLEQ_TRY_INIT(head) __extension__ ({ \
    __typeof__(&*(head)) __mb_q = (head); \
    unsigned long __mb_cookie; \
    int __mb_rc = musl_bsd_xsimpleq_cookie(&__mb_cookie); \
    if (__mb_rc == 0) { \
        __mb_q->sqx_cookie = __mb_cookie; \
        __mb_q->sqx_first = XSIMPLEQ_XOR(__mb_q, XSIMPLEQ_END(__mb_q)); \
        __mb_q->sqx_last = XSIMPLEQ_XOR(__mb_q, &__mb_q->sqx_first); \
    } \
    __mb_rc; \
})
#define XSIMPLEQ_INIT(head) do { \
    if (MUSL_BSD_XSIMPLEQ_TRY_INIT(head) != 0) abort(); \
} while (0)

/* Splice at an incoming slot. Copy the suffix link in its already encoded
   form; only a splice at the end changes the head's terminal slot. */
#define MUSL_BSD_XSIMPLEQ_INSERT(q, slot, node, field) do { \
    __typeof__((q)->sqx_last) __mb_in = (slot); \
    __typeof__(*__mb_in) __mb_new = (node); \
    __mb_new->field.sqx_next = *__mb_in; \
    if (XSIMPLEQ_NEXT(q, __mb_new, field) == NULL) \
        (q)->sqx_last = XSIMPLEQ_XOR(q, &__mb_new->field.sqx_next); \
    *__mb_in = XSIMPLEQ_XOR(q, __mb_new); \
} while (0)
#define XSIMPLEQ_INSERT_HEAD(head, node, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    MUSL_BSD_XSIMPLEQ_INSERT(__mb_q, &__mb_q->sqx_first, node, field); \
} while (0)
#define XSIMPLEQ_INSERT_AFTER(head, prev, node, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    MUSL_BSD_XSIMPLEQ_INSERT(__mb_q, &(prev)->field.sqx_next, node, field); \
} while (0)
#define XSIMPLEQ_INSERT_TAIL(head, node, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    __typeof__(__mb_q->sqx_first) __mb_new = (node); \
    __mb_new->field.sqx_next = XSIMPLEQ_XOR(__mb_q, XSIMPLEQ_END(__mb_q)); \
    *XSIMPLEQ_XOR(__mb_q, __mb_q->sqx_last) = XSIMPLEQ_XOR(__mb_q, __mb_new); \
    __mb_q->sqx_last = XSIMPLEQ_XOR(__mb_q, &__mb_new->field.sqx_next); \
} while (0)
#define MUSL_BSD_XSIMPLEQ_UNLINK(q, slot, field) do { \
    __typeof__((q)->sqx_last) __mb_in = (slot); \
    __typeof__(*__mb_in) __mb_old = XSIMPLEQ_XOR(q, *__mb_in); \
    *__mb_in = __mb_old->field.sqx_next; \
    if (XSIMPLEQ_XOR(q, *__mb_in) == NULL) (q)->sqx_last = XSIMPLEQ_XOR(q, __mb_in); \
} while (0)
#define XSIMPLEQ_REMOVE_HEAD(head, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    MUSL_BSD_XSIMPLEQ_UNLINK(__mb_q, &__mb_q->sqx_first, field); \
} while (0)
#define XSIMPLEQ_REMOVE_AFTER(head, prev, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    MUSL_BSD_XSIMPLEQ_UNLINK(__mb_q, &(prev)->field.sqx_next, field); \
} while (0)

#define TAILQ_HEAD(name, type) struct name { struct type *tqh_first; struct type **tqh_last; }
#define TAILQ_ENTRY(type) struct { struct type *tqe_next; struct type **tqe_prev; }
#define TAILQ_HEAD_INITIALIZER(head) { NULL, &(head).tqh_first }
#define TAILQ_END(head) NULL
#define TAILQ_FIRST(head) ((head)->tqh_first)
#define TAILQ_NEXT(node, field) ((node)->field.tqe_next)
#define TAILQ_EMPTY(head) (TAILQ_FIRST(head) == NULL)
#define TAILQ_INIT(head) MUSL_BSD_FIFO_INIT(head, tqh_first, tqh_last)

/* A slot is the first member of either layout. At the second member's
   address load the actual node **, not a head struct overlaid on an entry.
   For the sentinel this leads back to the terminal null link. */
#define MUSL_BSD_TAILQ_BACK(slot, name) \
    (**(__typeof__(((struct name *)0)->tqh_last) *) \
        ((uintptr_t)(slot) + offsetof(struct name, tqh_last)))
#define TAILQ_LAST(head, name) MUSL_BSD_TAILQ_BACK((head)->tqh_last, name)
#define TAILQ_PREV(node, name, field) MUSL_BSD_TAILQ_BACK((node)->field.tqe_prev, name)
#define TAILQ_FOREACH(cur, head, field) \
    MUSL_BSD_QUEUE_FOREACH(cur, TAILQ_FIRST(head), TAILQ_NEXT(cur, field))
#define TAILQ_FOREACH_SAFE(cur, head, field, saved) \
    MUSL_BSD_QUEUE_FOREACH_SAFE(cur, TAILQ_FIRST(head), TAILQ_NEXT(cur, field), saved)
#define TAILQ_FOREACH_REVERSE(cur, head, name, field) \
    MUSL_BSD_QUEUE_FOREACH(cur, TAILQ_LAST(head, name), TAILQ_PREV(cur, name, field))
#define TAILQ_FOREACH_REVERSE_SAFE(cur, head, name, field, saved) \
    MUSL_BSD_QUEUE_FOREACH_SAFE(cur, TAILQ_LAST(head, name), TAILQ_PREV(cur, name, field), saved)

/* An outgoing link is tracked by its successor, or by the head at end. */
#define MUSL_BSD_TAILQ_BACKLINK(q, after, field) \
    ((after) != NULL ? &(after)->field.tqe_prev : &(q)->tqh_last)
#define MUSL_BSD_TAILQ_ATTACH(member, incoming, after, backlink, field) do { \
    (member)->field.tqe_prev = (incoming); \
    (member)->field.tqe_next = (after); \
    *(backlink) = &(member)->field.tqe_next; \
    *(member)->field.tqe_prev = (member); \
} while (0)
#define MUSL_BSD_TAILQ_INSERT(q, slot, node, field) do { \
    __typeof__((q)->tqh_last) __mb_in = (slot); \
    __typeof__(*__mb_in) __mb_after = *__mb_in, __mb_new = (node); \
    MUSL_BSD_TAILQ_ATTACH(__mb_new, __mb_in, __mb_after, \
                          MUSL_BSD_TAILQ_BACKLINK(q, __mb_after, field), field); \
} while (0)
#define TAILQ_INSERT_HEAD(head, node, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    MUSL_BSD_TAILQ_INSERT(__mb_q, &__mb_q->tqh_first, node, field); \
} while (0)
#define TAILQ_INSERT_AFTER(head, pos, node, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    MUSL_BSD_TAILQ_INSERT(__mb_q, &TAILQ_NEXT(pos, field), node, field); \
} while (0)
#define TAILQ_INSERT_TAIL(head, node, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    __typeof__(__mb_q->tqh_first) __mb_new = (node); \
    MUSL_BSD_TAILQ_ATTACH(__mb_new, __mb_q->tqh_last, NULL, &__mb_q->tqh_last, field); \
} while (0)
#define TAILQ_INSERT_BEFORE(pos, node, field) do { \
    __typeof__(&*(pos)) __mb_after = (pos); \
    __typeof__(__mb_after->field.tqe_next) __mb_new = (node); \
    MUSL_BSD_TAILQ_ATTACH(__mb_new, __mb_after->field.tqe_prev, __mb_after, \
                          &__mb_after->field.tqe_prev, field); \
} while (0)
#define MUSL_BSD_TAILQ_INVALIDATE(entry) do { \
    _Q_INVALIDATE((entry)->tqe_prev); \
    _Q_INVALIDATE((entry)->tqe_next); \
} while (0)
#define TAILQ_REMOVE(head, node, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    __typeof__(&(node)->field) __mb_old = &(node)->field; \
    *MUSL_BSD_TAILQ_BACKLINK(__mb_q, __mb_old->tqe_next, field) = __mb_old->tqe_prev; \
    *__mb_old->tqe_prev = __mb_old->tqe_next; \
    MUSL_BSD_TAILQ_INVALIDATE(__mb_old); \
} while (0)
#define TAILQ_REPLACE(head, old, node, field) do { \
    __typeof__(&*(head)) __mb_q = (head); \
    __typeof__(&(old)->field) __mb_old = &(old)->field; \
    __typeof__(__mb_q->tqh_first) __mb_new = (node); \
    MUSL_BSD_TAILQ_ATTACH(__mb_new, __mb_old->tqe_prev, __mb_old->tqe_next, \
                          MUSL_BSD_TAILQ_BACKLINK(__mb_q, __mb_old->tqe_next, field), field); \
    MUSL_BSD_TAILQ_INVALIDATE(__mb_old); \
} while (0)
#define TAILQ_CONCAT(dst, src, field) do { \
    __typeof__(&*(dst)) __mb_dst = (dst); \
    __typeof__(&*(src)) __mb_src = (src); \
    if (!TAILQ_EMPTY(__mb_src)) { \
        __mb_src->tqh_first->field.tqe_prev = __mb_dst->tqh_last; \
        *__mb_dst->tqh_last = __mb_src->tqh_first; \
        __mb_dst->tqh_last = __mb_src->tqh_last; \
        TAILQ_INIT(__mb_src); \
    } \
} while (0)

#endif
