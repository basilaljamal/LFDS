/** @file circular_buffer.c
 * Bounded circular buffer operations using immutable state snapshots.
 */
#include "lfds_internal.h"

/** Immutable snapshot of the buffer's current ordered contents. */
typedef struct lfds_buffer_state {
    size_t count;
    size_t head;
    struct lfds_buffer_state *all_next;
    void *items[];
} lfds_buffer_state;

/** Fixed capacity and current/retained buffer state snapshots. */
struct lfds_circular_buffer {
    size_t capacity;
    _Atomic(lfds_buffer_state *) state;
    _Atomic(lfds_buffer_state *) allocations;
};

/**
 * Allocate storage for one buffer state.
 *
 * @param capacity Number of item slots.
 * @return The new state, or NULL if the size overflows or allocation fails.
 */
static lfds_buffer_state *buffer_state_create(size_t capacity)
{
    if (capacity > (SIZE_MAX - sizeof(lfds_buffer_state)) / sizeof(void *)) {
        return NULL;
    }
    return calloc(1, sizeof(lfds_buffer_state) + capacity * sizeof(void *));
}

/** Register a state snapshot for reclamation when its buffer is destroyed. */
static void buffer_state_register(_Atomic(lfds_buffer_state *) *allocations,
                                  lfds_buffer_state *state)
{
    state->all_next = atomic_load_explicit(allocations, memory_order_relaxed);
    while (!atomic_compare_exchange_weak_explicit(
        allocations, &state->all_next, state, memory_order_release, memory_order_relaxed)) {
    }
}

/**
 * Create an empty bounded circular buffer.
 *
 * @param capacity Maximum number of values; must be greater than zero.
 * @return The new buffer, or NULL if capacity is invalid or allocation fails.
 */
lfds_circular_buffer *lfds_circular_buffer_create(size_t capacity)
{
    if (capacity == 0 || capacity > SIZE_MAX / sizeof(void *)) {
        return NULL;
    }
    lfds_circular_buffer *buffer = calloc(1, sizeof(*buffer));
    if (buffer == NULL) {
        return NULL;
    }
    lfds_buffer_state *initial = buffer_state_create(capacity);
    if (initial == NULL) {
        free(buffer);
        return NULL;
    }
    buffer->capacity = capacity;
    atomic_init(&buffer->state, initial);
    atomic_init(&buffer->allocations, initial);
    return buffer;
}

/**
 * Destroy a buffer and reclaim all of its state snapshots.
 *
 * @param buffer Buffer to destroy; NULL is accepted.
 */
void lfds_circular_buffer_destroy(lfds_circular_buffer *buffer)
{
    if (buffer != NULL) {
        lfds_buffer_state *state =
            atomic_load_explicit(&buffer->allocations, memory_order_relaxed);
        while (state != NULL) {
            lfds_buffer_state *next = state->all_next;
            free(state);
            state = next;
        }
        free(buffer);
    }
}

/**
 * Copy a state into a fresh snapshot with values normalized to index zero.
 *
 * @param buffer Buffer whose capacity applies to the new state.
 * @param old State to copy.
 * @return The new state, or NULL if allocation fails.
 */
static lfds_buffer_state *buffer_state_clone(const lfds_circular_buffer *buffer,
                                             const lfds_buffer_state *old)
{
    lfds_buffer_state *next = buffer_state_create(buffer->capacity);
    if (next == NULL) {
        return NULL;
    }
    next->count = old->count;
    for (size_t i = 0; i < old->count; ++i) {
        next->items[i] = old->items[(old->head + i) % buffer->capacity];
    }
    return next;
}

/**
 * Append a value to the buffer.
 *
 * @param buffer Buffer to modify.
 * @param value Value to append; ownership remains with the caller.
 * @return LFDS_OK, LFDS_FULL, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_circular_buffer_write(lfds_circular_buffer *buffer, void *value)
{
    if (buffer == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    for (;;) {
        lfds_buffer_state *old = atomic_load_explicit(&buffer->state, memory_order_acquire);
        if (old->count == buffer->capacity) {
            return LFDS_FULL;
        }
        lfds_buffer_state *next = buffer_state_clone(buffer, old);
        if (next == NULL) {
            return LFDS_NO_MEMORY;
        }
        next->items[next->count++] = value;
        buffer_state_register(&buffer->allocations, next);
        if (atomic_compare_exchange_weak_explicit(
                &buffer->state, &old, next, memory_order_acq_rel, memory_order_acquire)) {
            return LFDS_OK;
        }
    }
}

/**
 * Remove and return the oldest value in the buffer.
 *
 * @param buffer Buffer to modify.
 * @param value Receives the removed value on success.
 * @return LFDS_OK, LFDS_EMPTY, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
lfds_status lfds_circular_buffer_read(lfds_circular_buffer *buffer, void **value)
{
    if (buffer == NULL || value == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    for (;;) {
        lfds_buffer_state *old = atomic_load_explicit(&buffer->state, memory_order_acquire);
        if (old->count == 0) {
            return LFDS_EMPTY;
        }
        lfds_buffer_state *next = buffer_state_create(buffer->capacity);
        if (next == NULL) {
            return LFDS_NO_MEMORY;
        }
        next->count = old->count - 1;
        for (size_t i = 0; i < next->count; ++i) {
            next->items[i] = old->items[(old->head + i + 1) % buffer->capacity];
        }
        void *result = old->items[old->head];
        buffer_state_register(&buffer->allocations, next);
        if (atomic_compare_exchange_weak_explicit(
                &buffer->state, &old, next, memory_order_acq_rel, memory_order_acquire)) {
            *value = result;
            return LFDS_OK;
        }
    }
}

/**
 * Return the number of values currently in the buffer.
 *
 * @param buffer Buffer to inspect.
 * @return Current item count, or zero when buffer is NULL.
 */
size_t lfds_circular_buffer_size(const lfds_circular_buffer *buffer)
{
    if (buffer == NULL) {
        return 0;
    }
    lfds_buffer_state *state = atomic_load_explicit(&buffer->state, memory_order_acquire);
    return state->count;
}
