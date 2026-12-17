/** @file stack.c
 * Lock-free LIFO stack operations.
 */
#include "lfds_internal.h"

/** Stack state and a chain retaining all allocated nodes until destruction. */
struct lfds_stack {
    _Atomic(lfds_node *) state;
    _Atomic(lfds_node *) allocations;
};

/** Create an empty concurrent LIFO stack. */
lfds_stack *lfds_stack_create(void)
{
    lfds_stack *stack = lfds_container_create(sizeof(*stack));
    if (stack != NULL) {
        atomic_init(&stack->state, NULL);
        atomic_init(&stack->allocations, NULL);
    }
    return stack;
}

/**
 * Destroy a stack and reclaim its internal nodes.
 *
 * @param stack Stack to destroy; NULL is accepted.
 */
void lfds_stack_destroy(lfds_stack *stack)
{
    if (stack != NULL) {
        lfds_nodes_destroy(atomic_load_explicit(&stack->allocations, memory_order_relaxed));
        free(stack);
    }
}

/**
 * Push a value onto the top of a stack.
 *
 * @param stack Stack to modify.
 * @param value Value to push; ownership remains with the caller.
 * @return LFDS_OK, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_stack_push(lfds_stack *stack, void *value)
{
    if (stack == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    lfds_node *node = lfds_node_create(&stack->allocations, value, NULL);
    if (node == NULL) {
        return LFDS_NO_MEMORY;
    }
    for (;;) {
        lfds_node *old = atomic_load_explicit(&stack->state, memory_order_acquire);
        node->next = old;
        if (atomic_compare_exchange_weak_explicit(
                &stack->state, &old, node, memory_order_acq_rel, memory_order_acquire)) {
            return LFDS_OK;
        }
    }
}

/**
 * Remove and return the top value of a stack.
 *
 * @param stack Stack to modify.
 * @param value Receives the removed value on success.
 * @return LFDS_OK, LFDS_EMPTY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_stack_pop(lfds_stack *stack, void **value)
{
    if (stack == NULL || value == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    for (;;) {
        lfds_node *old = atomic_load_explicit(&stack->state, memory_order_acquire);
        if (old == NULL) {
            return LFDS_EMPTY;
        }
        lfds_node *next = old->next;
        if (atomic_compare_exchange_weak_explicit(
                &stack->state, &old, next, memory_order_acq_rel, memory_order_acquire)) {
            *value = old->value;
            return LFDS_OK;
        }
    }
}
