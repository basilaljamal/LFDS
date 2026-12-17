#ifndef LFDS_INTERNAL_H
#define LFDS_INTERNAL_H

/** @file lfds_internal.h
 * Private helpers shared by the data-structure implementations.
 */
#include "lfds.h"

#include <stdatomic.h>
#include <stdlib.h>

/**
 * Node shared by the linked container implementations.
 *
 * The value chain is published atomically; all_next separately tracks every
 * allocated node so nodes can be reclaimed when the owning container is
 * destroyed.
 */
typedef struct lfds_node {
    void *value;
    struct lfds_node *next;
    struct lfds_node *all_next;
} lfds_node;

/**
 * Allocate and zero-initialize a container object.
 *
 * @param size Number of bytes to allocate.
 * @return Pointer to the allocated object, or NULL if allocation fails.
 */
static inline void *lfds_container_create(size_t size)
{
    return calloc(1, size);
}

/**
 * Allocate a node and register it in the container's allocation chain.
 *
 * @param allocations Atomic head of the allocation chain.
 * @param value Value stored in the node.
 * @param next Next node in the published value chain.
 * @return The new node, or NULL if allocation fails.
 */
static inline lfds_node *lfds_node_create(_Atomic(lfds_node *) *allocations,
                                          void *value,
                                          lfds_node *next)
{
    lfds_node *node = malloc(sizeof(*node));
    if (node == NULL) {
        return NULL;
    }

    node->value = value;
    node->next = next;
    node->all_next = atomic_load_explicit(allocations, memory_order_relaxed);
    while (!atomic_compare_exchange_weak_explicit(
        allocations, &node->all_next, node, memory_order_release, memory_order_relaxed)) {
    }
    return node;
}

/**
 * Free every node in an allocation chain.
 *
 * @param node Head of the allocation chain; may be NULL.
 */
static inline void lfds_nodes_destroy(lfds_node *node)
{
    while (node != NULL) {
        lfds_node *next = node->all_next;
        free(node);
        node = next;
    }
}

/**
 * Copy nodes from first up to, but not including, stop.
 *
 * @param allocations Allocation chain to register copied nodes in.
 * @param first First node to copy.
 * @param stop End marker, or NULL to copy through the end.
 * @param head Receives the head of the copied chain on success.
 * @return LFDS_OK or LFDS_NO_MEMORY.
 */
static inline lfds_status lfds_clone_chain(_Atomic(lfds_node *) *allocations,
                                           lfds_node *first,
                                           lfds_node *stop,
                                           lfds_node **head)
{
    lfds_node *new_head = NULL;
    lfds_node *tail = NULL;

    for (lfds_node *node = first; node != stop; node = node->next) {
        lfds_node *copy = lfds_node_create(allocations, node->value, NULL);
        if (copy == NULL) {
            return LFDS_NO_MEMORY;
        }
        if (tail == NULL) {
            new_head = copy;
        } else {
            tail->next = copy;
        }
        tail = copy;
    }
    *head = new_head;
    return LFDS_OK;
}

/**
 * Append a detached node to a head/tail chain pair.
 *
 * @param head Address of the chain head.
 * @param tail Address of the chain tail.
 * @param node Node to append.
 */
static inline void lfds_append_node(lfds_node **head,
                                    lfds_node **tail,
                                    lfds_node *node)
{
    if (*tail == NULL) {
        *head = node;
    } else {
        (*tail)->next = node;
    }
    *tail = node;
}

#endif
