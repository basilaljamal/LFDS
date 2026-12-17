/** @file priority_queue.c
 * Lock-free comparator-ordered priority queue operations.
 */
#include "lfds_internal.h"

/** Ordered node chain, comparison callback, and retained node allocations. */
struct lfds_priority_queue {
    _Atomic(lfds_node *) state;
    _Atomic(lfds_node *) allocations;
    lfds_compare_fn compare;
    void *context;
};

/**
 * Create an empty priority queue.
 *
 * @param compare Callback defining the ordering of values.
 * @param context Context passed to compare.
 * @return The new queue, or NULL if compare is NULL or allocation fails.
 */
lfds_priority_queue *lfds_priority_queue_create(lfds_compare_fn compare,
                                                void *context)
{
    if (compare == NULL) {
        return NULL;
    }
    lfds_priority_queue *queue = lfds_container_create(sizeof(*queue));
    if (queue != NULL) {
        atomic_init(&queue->state, NULL);
        atomic_init(&queue->allocations, NULL);
        queue->compare = compare;
        queue->context = context;
    }
    return queue;
}

/**
 * Destroy a priority queue and reclaim its internal nodes.
 *
 * @param queue Queue to destroy; NULL is accepted.
 */
void lfds_priority_queue_destroy(lfds_priority_queue *queue)
{
    if (queue != NULL) {
        lfds_nodes_destroy(atomic_load_explicit(&queue->allocations, memory_order_relaxed));
        free(queue);
    }
}

/**
 * Insert a value in comparator order.
 *
 * The value with the lowest comparator result is popped first.
 *
 * @param queue Queue to modify.
 * @param value Value to insert; ownership remains with the caller.
 * @return LFDS_OK, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_priority_queue_push(lfds_priority_queue *queue, void *value)
{
    if (queue == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    for (;;) {
        lfds_node *old = atomic_load_explicit(&queue->state, memory_order_acquire);
        lfds_node *position = old;
        while (position != NULL &&
               queue->compare(position->value, value, queue->context) <= 0) {
            position = position->next;
        }
        lfds_node *prefix = NULL;
        lfds_status status = lfds_clone_chain(&queue->allocations, old, position, &prefix);
        if (status != LFDS_OK) {
            return status;
        }
        lfds_node *tail = prefix;
        while (tail != NULL && tail->next != NULL) {
            tail = tail->next;
        }
        lfds_node *added = lfds_node_create(&queue->allocations, value, position);
        if (added == NULL) {
            return LFDS_NO_MEMORY;
        }
        if (tail != NULL) {
            tail->next = added;
        } else {
            prefix = added;
        }
        if (atomic_compare_exchange_weak_explicit(
                &queue->state, &old, prefix, memory_order_acq_rel, memory_order_acquire)) {
            return LFDS_OK;
        }
    }
}

/**
 * Remove and return the highest-priority value.
 *
 * @param queue Queue to modify.
 * @param value Receives the removed value on success.
 * @return LFDS_OK, LFDS_EMPTY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_priority_queue_pop(lfds_priority_queue *queue, void **value)
{
    if (queue == NULL || value == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    for (;;) {
        lfds_node *old = atomic_load_explicit(&queue->state, memory_order_acquire);
        if (old == NULL) {
            return LFDS_EMPTY;
        }
        lfds_node *next = old->next;
        if (atomic_compare_exchange_weak_explicit(
                &queue->state, &old, next, memory_order_acq_rel, memory_order_acquire)) {
            *value = old->value;
            return LFDS_OK;
        }
    }
}

/**
 * Read the highest-priority value without removing it.
 *
 * @param queue Queue to inspect.
 * @param value Receives the first value on success.
 * @return LFDS_OK, LFDS_EMPTY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_priority_queue_peek(const lfds_priority_queue *queue, void **value)
{
    if (queue == NULL || value == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    lfds_node *head = atomic_load_explicit(&queue->state, memory_order_acquire);
    if (head == NULL) {
        return LFDS_EMPTY;
    }
    *value = head->value;
    return LFDS_OK;
}
