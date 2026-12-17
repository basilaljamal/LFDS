/** @file linked_list.c
 * Set-like lock-free linked list operations.
 */
#include "lfds_internal.h"

/** Set-like node chain, equality callback, and retained node allocations. */
struct lfds_linked_list {
    _Atomic(lfds_node *) state;
    _Atomic(lfds_node *) allocations;
    lfds_equal_fn equal;
    void *context;
};

/**
 * Create an empty set-like linked list.
 *
 * @param equal Callback used to test whether values are duplicates.
 * @param context Context passed to equal.
 * @return The new list, or NULL if equal is NULL or allocation fails.
 */
lfds_linked_list *lfds_linked_list_create(lfds_equal_fn equal, void *context)
{
    if (equal == NULL) {
        return NULL;
    }
    lfds_linked_list *list = lfds_container_create(sizeof(*list));
    if (list != NULL) {
        atomic_init(&list->state, NULL);
        atomic_init(&list->allocations, NULL);
        list->equal = equal;
        list->context = context;
    }
    return list;
}

/**
 * Destroy a linked list and reclaim its internal nodes.
 *
 * @param list List to destroy; NULL is accepted.
 */
void lfds_linked_list_destroy(lfds_linked_list *list)
{
    if (list != NULL) {
        lfds_nodes_destroy(atomic_load_explicit(&list->allocations, memory_order_relaxed));
        free(list);
    }
}

/**
 * Add a value unless an equal value is already present.
 *
 * @param list List to modify.
 * @param value Value to add; ownership remains with the caller.
 * @return LFDS_OK, LFDS_EXISTS, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_linked_list_add(lfds_linked_list *list, void *value)
{
    if (list == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    lfds_node *node = NULL;
    for (;;) {
        lfds_node *old = atomic_load_explicit(&list->state, memory_order_acquire);
        for (lfds_node *cursor = old; cursor != NULL; cursor = cursor->next) {
            if (list->equal(cursor->value, value, list->context)) {
                return LFDS_EXISTS;
            }
        }
        if (node == NULL) {
            node = lfds_node_create(&list->allocations, value, NULL);
            if (node == NULL) {
                return LFDS_NO_MEMORY;
            }
        }
        node->next = old;
        if (atomic_compare_exchange_weak_explicit(
                &list->state, &old, node, memory_order_acq_rel, memory_order_acquire)) {
            return LFDS_OK;
        }
    }
}

/**
 * Remove the first value equal to the requested value.
 *
 * @param list List to modify.
 * @param value Value used for the equality search.
 * @return LFDS_OK, LFDS_NOT_FOUND, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_linked_list_remove(lfds_linked_list *list, const void *value)
{
    if (list == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    for (;;) {
        lfds_node *old = atomic_load_explicit(&list->state, memory_order_acquire);
        lfds_node *target = old;
        while (target != NULL && !list->equal(target->value, value, list->context)) {
            target = target->next;
        }
        if (target == NULL) {
            return LFDS_NOT_FOUND;
        }
        lfds_node *prefix = NULL;
        lfds_status status = lfds_clone_chain(&list->allocations, old, target, &prefix);
        if (status != LFDS_OK) {
            return status;
        }
        if (prefix != NULL) {
            lfds_node *tail = prefix;
            while (tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = target->next;
        } else {
            prefix = target->next;
        }
        if (atomic_compare_exchange_weak_explicit(
                &list->state, &old, prefix, memory_order_acq_rel, memory_order_acquire)) {
            return LFDS_OK;
        }
    }
}

/**
 * Test whether the list contains a value equal to the requested value.
 *
 * @param list List to search.
 * @param value Value used for the equality search.
 * @return true if found; false if absent or list is NULL.
 */
bool lfds_linked_list_contains(const lfds_linked_list *list, const void *value)
{
    if (list == NULL) {
        return false;
    }
    lfds_node *node = atomic_load_explicit(&list->state, memory_order_acquire);
    while (node != NULL) {
        if (list->equal(node->value, value, list->context)) {
            return true;
        }
        node = node->next;
    }
    return false;
}

/**
 * Count the values in a list snapshot.
 *
 * @param list List to inspect.
 * @return Number of values, or zero when list is NULL.
 */
size_t lfds_linked_list_size(const lfds_linked_list *list)
{
    if (list == NULL) {
        return 0;
    }
    size_t size = 0;
    for (lfds_node *node = atomic_load_explicit(&list->state, memory_order_acquire);
         node != NULL; node = node->next) {
        size++;
    }
    return size;
}
