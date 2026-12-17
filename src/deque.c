/** @file deque.c
 * Lock-free double-ended queue operations.
 */
#include "lfds_internal.h"

/** Deque state and a chain retaining all allocated nodes until destruction. */
struct lfds_deque {
    _Atomic(lfds_node *) state;
    _Atomic(lfds_node *) allocations;
};

/** Create an empty double-ended queue. */
lfds_deque *lfds_deque_create(void)
{
    lfds_deque *deque = lfds_container_create(sizeof(*deque));
    if (deque != NULL) {
        atomic_init(&deque->state, NULL);
        atomic_init(&deque->allocations, NULL);
    }
    return deque;
}

/**
 * Destroy a deque and reclaim its internal nodes.
 *
 * @param deque Deque to destroy; NULL is accepted.
 */
void lfds_deque_destroy(lfds_deque *deque)
{
    if (deque != NULL) {
        lfds_nodes_destroy(atomic_load_explicit(&deque->allocations, memory_order_relaxed));
        free(deque);
    }
}

/**
 * Insert a value at the front of a deque.
 *
 * @param deque Deque to modify.
 * @param value Value to insert; ownership remains with the caller.
 * @return LFDS_OK, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_deque_push_front(lfds_deque *deque, void *value)
{
    if (deque == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    lfds_node *node = lfds_node_create(&deque->allocations, value, NULL);
    if (node == NULL) {
        return LFDS_NO_MEMORY;
    }
    for (;;) {
        lfds_node *old = atomic_load_explicit(&deque->state, memory_order_acquire);
        node->next = old;
        if (atomic_compare_exchange_weak_explicit(
                &deque->state, &old, node, memory_order_acq_rel, memory_order_acquire)) {
            return LFDS_OK;
        }
    }
}

/**
 * Insert a value at the back of a deque.
 *
 * @param deque Deque to modify.
 * @param value Value to insert; ownership remains with the caller.
 * @return LFDS_OK, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_deque_push_back(lfds_deque *deque, void *value)
{
    if (deque == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    for (;;) {
        lfds_node *old = atomic_load_explicit(&deque->state, memory_order_acquire);
        lfds_node *head = NULL;
        lfds_status status = lfds_clone_chain(&deque->allocations, old, NULL, &head);
        if (status != LFDS_OK) {
            return status;
        }
        lfds_node *tail = head;
        while (tail != NULL && tail->next != NULL) {
            tail = tail->next;
        }
        lfds_node *added = lfds_node_create(&deque->allocations, value, NULL);
        if (added == NULL) {
            return LFDS_NO_MEMORY;
        }
        lfds_append_node(&head, &tail, added);
        if (atomic_compare_exchange_weak_explicit(
                &deque->state, &old, head, memory_order_acq_rel, memory_order_acquire)) {
            return LFDS_OK;
        }
    }
}

/**
 * Remove the current head of an atomic node chain.
 *
 * @param state Atomic head of the deque chain.
 * @param value Receives the removed value.
 * @return LFDS_OK or LFDS_EMPTY.
 */
static lfds_status deque_pop_front(_Atomic(lfds_node *) *state, void **value)
{
    for (;;) {
        lfds_node *old = atomic_load_explicit(state, memory_order_acquire);
        if (old == NULL) {
            return LFDS_EMPTY;
        }
        lfds_node *next = old->next;
        if (atomic_compare_exchange_weak_explicit(
                state, &old, next, memory_order_acq_rel, memory_order_acquire)) {
            *value = old->value;
            return LFDS_OK;
        }
    }
}

/**
 * Remove and return the value at the front of a deque.
 *
 * @param deque Deque to modify.
 * @param value Receives the removed value on success.
 * @return LFDS_OK, LFDS_EMPTY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_deque_pop_front(lfds_deque *deque, void **value)
{
    if (deque == NULL || value == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    return deque_pop_front(&deque->state, value);
}

/**
 * Remove and return the value at the back of a deque.
 *
 * @param deque Deque to modify.
 * @param value Receives the removed value on success.
 * @return LFDS_OK, LFDS_EMPTY, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_deque_pop_back(lfds_deque *deque, void **value)
{
    if (deque == NULL || value == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    for (;;) {
        lfds_node *old = atomic_load_explicit(&deque->state, memory_order_acquire);
        if (old == NULL) {
            return LFDS_EMPTY;
        }
        lfds_node *last = old;
        while (last->next != NULL) {
            last = last->next;
        }
        lfds_node *head = NULL;
        lfds_status status = lfds_clone_chain(&deque->allocations, old, last, &head);
        if (status != LFDS_OK) {
            return status;
        }
        if (atomic_compare_exchange_weak_explicit(
                &deque->state, &old, head, memory_order_acq_rel, memory_order_acquire)) {
            *value = last->value;
            return LFDS_OK;
        }
    }
}
