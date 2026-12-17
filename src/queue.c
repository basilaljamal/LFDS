/** @file queue.c
 * Lock-free FIFO queue operations.
 */
#include "lfds_internal.h"

/** Queue state and a chain retaining all allocated nodes until destruction. */
struct lfds_queue {
    _Atomic(lfds_node *) state;
    _Atomic(lfds_node *) allocations;
};

/** Create an empty concurrent FIFO queue. */
lfds_queue *lfds_queue_create(void)
{
    lfds_queue *queue = lfds_container_create(sizeof(*queue));
    if (queue != NULL) {
        atomic_init(&queue->state, NULL);
        atomic_init(&queue->allocations, NULL);
    }
    return queue;
}

/**
 * Destroy a queue and reclaim its internal nodes.
 *
 * @param queue Queue to destroy; NULL is accepted.
 */
void lfds_queue_destroy(lfds_queue *queue)
{
    if (queue != NULL) {
        lfds_nodes_destroy(atomic_load_explicit(&queue->allocations, memory_order_relaxed));
        free(queue);
    }
}

/**
 * Add a value to the tail of a queue.
 *
 * @param queue Queue to modify.
 * @param value Value to enqueue; ownership remains with the caller.
 * @return LFDS_OK, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_queue_enqueue(lfds_queue *queue, void *value)
{
    if (queue == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }

    for (;;) {
        lfds_node *old = atomic_load_explicit(&queue->state, memory_order_acquire);
        lfds_node *head = NULL;
        lfds_status status = lfds_clone_chain(&queue->allocations, old, NULL, &head);
        if (status != LFDS_OK) {
            return status;
        }
        lfds_node *tail = head;
        while (tail != NULL && tail->next != NULL) {
            tail = tail->next;
        }
        lfds_node *added = lfds_node_create(&queue->allocations, value, NULL);
        if (added == NULL) {
            return LFDS_NO_MEMORY;
        }
        lfds_append_node(&head, &tail, added);
        if (atomic_compare_exchange_weak_explicit(
                &queue->state, &old, head, memory_order_acq_rel, memory_order_acquire)) {
            return LFDS_OK;
        }
    }
}

/**
 * Remove and return the value at the head of a queue.
 *
 * @param queue Queue to modify.
 * @param value Receives the removed value on success.
 * @return LFDS_OK, LFDS_EMPTY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_queue_dequeue(lfds_queue *queue, void **value)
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
