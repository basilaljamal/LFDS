/** @file spsc_queue.c
 * Bounded single-producer, single-consumer queue operations.
 */
#include "lfds_internal.h"

/** Ring storage and producer/consumer indices for a bounded SPSC queue. */
struct lfds_spsc_queue {
    size_t capacity;
    _Atomic size_t head;
    _Atomic size_t tail;
    void **items;
};

/**
 * Create a bounded single-producer, single-consumer queue.
 *
 * @param capacity Maximum number of values the queue can hold; must be > 0.
 * @return The new queue, or NULL if capacity is invalid or allocation fails.
 */
lfds_spsc_queue *lfds_spsc_queue_create(size_t capacity)
{
    if (capacity == 0 || capacity >= SIZE_MAX / 2 ||
        capacity > SIZE_MAX / sizeof(void *)) {
        return NULL;
    }
    lfds_spsc_queue *queue = calloc(1, sizeof(*queue));
    if (queue == NULL) {
        return NULL;
    }
    queue->items = calloc(capacity, sizeof(*queue->items));
    if (queue->items == NULL) {
        free(queue);
        return NULL;
    }
    queue->capacity = capacity;
    atomic_init(&queue->head, 0);
    atomic_init(&queue->tail, 0);
    return queue;
}

/**
 * Destroy an SPSC queue and release its storage.
 *
 * @param queue Queue to destroy; NULL is accepted.
 */
void lfds_spsc_queue_destroy(lfds_spsc_queue *queue)
{
    if (queue != NULL) {
        free(queue->items);
        free(queue);
    }
}

/**
 * Push a value from the single producer.
 *
 * @param queue Queue to modify.
 * @param value Value to push; ownership remains with the caller.
 * @return LFDS_OK, LFDS_FULL, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_spsc_queue_push(lfds_spsc_queue *queue, void *value)
{
    if (queue == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    size_t head = atomic_load_explicit(&queue->head, memory_order_relaxed);
    size_t tail = atomic_load_explicit(&queue->tail, memory_order_acquire);
    if (head - tail >= queue->capacity) {
        return LFDS_FULL;
    }
    queue->items[head % queue->capacity] = value;
    atomic_store_explicit(&queue->head, head + 1, memory_order_release);
    return LFDS_OK;
}

/**
 * Pop a value for the single consumer.
 *
 * @param queue Queue to modify.
 * @param value Receives the popped value on success.
 * @return LFDS_OK, LFDS_EMPTY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_spsc_queue_pop(lfds_spsc_queue *queue, void **value)
{
    if (queue == NULL || value == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    size_t tail = atomic_load_explicit(&queue->tail, memory_order_relaxed);
    size_t head = atomic_load_explicit(&queue->head, memory_order_acquire);
    if (tail == head) {
        return LFDS_EMPTY;
    }
    *value = queue->items[tail % queue->capacity];
    atomic_store_explicit(&queue->tail, tail + 1, memory_order_release);
    return LFDS_OK;
}
