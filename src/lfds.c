#include "lfds.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

typedef struct lfds_node {
    void *value;
    struct lfds_node *next;
    struct lfds_node *all_next;
} lfds_node;

typedef struct {
    void *key;
    void *value;
    uint64_t hash;
    bool occupied;
} lfds_map_entry;

typedef struct lfds_map_state {
    size_t count;
    size_t capacity;
    struct lfds_map_state *all_next;
    lfds_map_entry entries[];
} lfds_map_state;

typedef struct lfds_buffer_state {
    size_t count;
    size_t head;
    struct lfds_buffer_state *all_next;
    void *items[];
} lfds_buffer_state;

struct lfds_queue {
    _Atomic(lfds_node *) state;
    _Atomic(lfds_node *) allocations;
};

struct lfds_stack {
    _Atomic(lfds_node *) state;
    _Atomic(lfds_node *) allocations;
};

struct lfds_spsc_queue {
    size_t capacity;
    _Atomic size_t head;
    _Atomic size_t tail;
    void **items;
};

struct lfds_hashmap {
    _Atomic(lfds_map_state *) state;
    _Atomic(lfds_map_state *) allocations;
    lfds_hash_fn hash;
    lfds_equal_fn equal;
    void *context;
};

struct lfds_priority_queue {
    _Atomic(lfds_node *) state;
    _Atomic(lfds_node *) allocations;
    lfds_compare_fn compare;
    void *context;
};

struct lfds_circular_buffer {
    size_t capacity;
    _Atomic(lfds_buffer_state *) state;
    _Atomic(lfds_buffer_state *) allocations;
};

struct lfds_deque {
    _Atomic(lfds_node *) state;
    _Atomic(lfds_node *) allocations;
};

struct lfds_linked_list {
    _Atomic(lfds_node *) state;
    _Atomic(lfds_node *) allocations;
    lfds_equal_fn equal;
    void *context;
};

static lfds_node *node_create(_Atomic(lfds_node *) *allocations,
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

static void nodes_destroy(lfds_node *node)
{
    while (node != NULL) {
        lfds_node *next = node->all_next;
        free(node);
        node = next;
    }
}

static void *container_create(size_t size)
{
    return calloc(1, size);
}

static lfds_status clone_chain(_Atomic(lfds_node *) *allocations,
                               lfds_node *first,
                               lfds_node *stop,
                               lfds_node **head)
{
    lfds_node *new_head = NULL;
    lfds_node *tail = NULL;

    for (lfds_node *node = first; node != stop; node = node->next) {
        lfds_node *copy = node_create(allocations, node->value, NULL);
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

static void append_node(lfds_node **head, lfds_node **tail, lfds_node *node)
{
    if (*tail == NULL) {
        *head = node;
    } else {
        (*tail)->next = node;
    }
    *tail = node;
}

lfds_queue *lfds_queue_create(void)
{
    lfds_queue *queue = container_create(sizeof(*queue));
    if (queue != NULL) {
        atomic_init(&queue->state, NULL);
        atomic_init(&queue->allocations, NULL);
    }
    return queue;
}

void lfds_queue_destroy(lfds_queue *queue)
{
    if (queue != NULL) {
        nodes_destroy(atomic_load_explicit(&queue->allocations, memory_order_relaxed));
        free(queue);
    }
}

lfds_status lfds_queue_enqueue(lfds_queue *queue, void *value)
{
    if (queue == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }

    for (;;) {
        lfds_node *old = atomic_load_explicit(&queue->state, memory_order_acquire);
        lfds_node *head = NULL;
        lfds_status status = clone_chain(&queue->allocations, old, NULL, &head);
        if (status != LFDS_OK) {
            return status;
        }
        lfds_node *tail = head;
        while (tail != NULL && tail->next != NULL) {
            tail = tail->next;
        }
        lfds_node *added = node_create(&queue->allocations, value, NULL);
        if (added == NULL) {
            return LFDS_NO_MEMORY;
        }
        append_node(&head, &tail, added);
        if (atomic_compare_exchange_weak_explicit(
                &queue->state, &old, head, memory_order_acq_rel, memory_order_acquire)) {
            return LFDS_OK;
        }
    }
}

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

lfds_stack *lfds_stack_create(void)
{
    lfds_stack *stack = container_create(sizeof(*stack));
    if (stack != NULL) {
        atomic_init(&stack->state, NULL);
        atomic_init(&stack->allocations, NULL);
    }
    return stack;
}

void lfds_stack_destroy(lfds_stack *stack)
{
    if (stack != NULL) {
        nodes_destroy(atomic_load_explicit(&stack->allocations, memory_order_relaxed));
        free(stack);
    }
}

lfds_status lfds_stack_push(lfds_stack *stack, void *value)
{
    if (stack == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    lfds_node *node = node_create(&stack->allocations, value, NULL);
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

void lfds_spsc_queue_destroy(lfds_spsc_queue *queue)
{
    if (queue != NULL) {
        free(queue->items);
        free(queue);
    }
}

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

static lfds_map_state *map_state_create(size_t capacity)
{
    if (capacity > (SIZE_MAX - sizeof(lfds_map_state)) / sizeof(lfds_map_entry)) {
        return NULL;
    }
    lfds_map_state *state = calloc(1, sizeof(*state) + capacity * sizeof(state->entries[0]));
    if (state != NULL) {
        state->capacity = capacity;
    }
    return state;
}

static void map_state_register(_Atomic(lfds_map_state *) *allocations,
                               lfds_map_state *state)
{
    state->all_next = atomic_load_explicit(allocations, memory_order_relaxed);
    while (!atomic_compare_exchange_weak_explicit(
        allocations, &state->all_next, state, memory_order_release, memory_order_relaxed)) {
    }
}

static size_t map_find_slot(const lfds_map_state *state,
                            uint64_t hash,
                            const void *key,
                            lfds_equal_fn equal,
                            void *context,
                            bool *found)
{
    size_t index = (size_t)hash & (state->capacity - 1);
    for (size_t probe = 0; probe < state->capacity; ++probe) {
        const lfds_map_entry *entry = &state->entries[index];
        if (!entry->occupied) {
            *found = false;
            return index;
        }
        if (entry->hash == hash && equal(entry->key, key, context)) {
            *found = true;
            return index;
        }
        index = (index + 1) & (state->capacity - 1);
    }
    *found = false;
    return state->capacity;
}

static size_t map_find_empty_slot(const lfds_map_state *state, uint64_t hash)
{
    size_t index = (size_t)hash & (state->capacity - 1);
    while (state->entries[index].occupied) {
        index = (index + 1) & (state->capacity - 1);
    }
    return index;
}

static void map_copy_entries(lfds_map_state *destination,
                             const lfds_map_state *source,
                             size_t skip)
{
    for (size_t i = 0; i < source->capacity; ++i) {
        const lfds_map_entry *entry = &source->entries[i];
        if (!entry->occupied || i == skip) {
            continue;
        }
        size_t index = map_find_empty_slot(destination, entry->hash);
        destination->entries[index] = *entry;
        destination->count++;
    }
}

lfds_hashmap *lfds_hashmap_create(size_t initial_capacity,
                                  lfds_hash_fn hash,
                                  lfds_equal_fn equal,
                                  void *context)
{
    if (hash == NULL || equal == NULL) {
        return NULL;
    }
    size_t capacity = 8;
    while (capacity < initial_capacity) {
        if (capacity > SIZE_MAX / 2) {
            return NULL;
        }
        capacity *= 2;
    }
    lfds_hashmap *map = calloc(1, sizeof(*map));
    if (map == NULL) {
        return NULL;
    }
    lfds_map_state *initial = map_state_create(capacity);
    if (initial == NULL) {
        free(map);
        return NULL;
    }
    map->hash = hash;
    map->equal = equal;
    map->context = context;
    atomic_init(&map->state, initial);
    atomic_init(&map->allocations, initial);
    return map;
}

void lfds_hashmap_destroy(lfds_hashmap *map)
{
    if (map != NULL) {
        lfds_map_state *state = atomic_load_explicit(&map->allocations, memory_order_relaxed);
        while (state != NULL) {
            lfds_map_state *next = state->all_next;
            free(state);
            state = next;
        }
        free(map);
    }
}

lfds_status lfds_hashmap_put(lfds_hashmap *map, const void *key, void *value,
                             bool *replaced)
{
    if (map == NULL || replaced == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    uint64_t hash = map->hash(key, map->context);
    for (;;) {
        lfds_map_state *old = atomic_load_explicit(&map->state, memory_order_acquire);
        bool found = false;
        size_t old_slot = map_find_slot(old, hash, key, map->equal, map->context, &found);
        size_t capacity = old->capacity;
        if (!found && old->count >= capacity - capacity / 3) {
            if (capacity > SIZE_MAX / 2) {
                return LFDS_NO_MEMORY;
            }
            capacity *= 2;
        }

        lfds_map_state *next = map_state_create(capacity);
        if (next == NULL) {
            return LFDS_NO_MEMORY;
        }
        map_copy_entries(next, old, found ? old_slot : SIZE_MAX);
        if (found) {
            bool ignored = false;
            size_t slot = map_find_slot(next, hash, key, map->equal, map->context, &ignored);
            next->entries[slot] = old->entries[old_slot];
            next->entries[slot].value = value;
            next->count++;
        } else {
            bool ignored = false;
            size_t slot = map_find_slot(next, hash, key, map->equal, map->context, &ignored);
            next->entries[slot] = (lfds_map_entry){(void *)key, value, hash, true};
            next->count++;
        }
        map_state_register(&map->allocations, next);
        if (atomic_compare_exchange_weak_explicit(
                &map->state, &old, next, memory_order_acq_rel, memory_order_acquire)) {
            *replaced = found;
            return LFDS_OK;
        }
    }
}

lfds_status lfds_hashmap_get(const lfds_hashmap *map, const void *key, void **value)
{
    if (map == NULL || value == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    uint64_t hash = map->hash(key, map->context);
    lfds_map_state *state = atomic_load_explicit(&map->state, memory_order_acquire);
    bool found = false;
    size_t slot = map_find_slot(state, hash, key, map->equal, map->context, &found);
    if (!found) {
        return LFDS_NOT_FOUND;
    }
    *value = state->entries[slot].value;
    return LFDS_OK;
}

lfds_status lfds_hashmap_remove(lfds_hashmap *map, const void *key, void **value)
{
    if (map == NULL || value == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    uint64_t hash = map->hash(key, map->context);
    for (;;) {
        lfds_map_state *old = atomic_load_explicit(&map->state, memory_order_acquire);
        bool found = false;
        size_t slot = map_find_slot(old, hash, key, map->equal, map->context, &found);
        if (!found) {
            return LFDS_NOT_FOUND;
        }
        lfds_map_state *next = map_state_create(old->capacity);
        if (next == NULL) {
            return LFDS_NO_MEMORY;
        }
        map_copy_entries(next, old, slot);
        map_state_register(&map->allocations, next);
        if (atomic_compare_exchange_weak_explicit(
                &map->state, &old, next, memory_order_acq_rel, memory_order_acquire)) {
            *value = old->entries[slot].value;
            return LFDS_OK;
        }
    }
}

size_t lfds_hashmap_size(const lfds_hashmap *map)
{
    if (map == NULL) {
        return 0;
    }
    lfds_map_state *state = atomic_load_explicit(&map->state, memory_order_acquire);
    return state->count;
}

lfds_priority_queue *lfds_priority_queue_create(lfds_compare_fn compare,
                                                void *context)
{
    if (compare == NULL) {
        return NULL;
    }
    lfds_priority_queue *queue = container_create(sizeof(*queue));
    if (queue != NULL) {
        atomic_init(&queue->state, NULL);
        atomic_init(&queue->allocations, NULL);
        queue->compare = compare;
        queue->context = context;
    }
    return queue;
}

void lfds_priority_queue_destroy(lfds_priority_queue *queue)
{
    if (queue != NULL) {
        nodes_destroy(atomic_load_explicit(&queue->allocations, memory_order_relaxed));
        free(queue);
    }
}

lfds_status lfds_priority_queue_push(lfds_priority_queue *queue, void *value)
{
    if (queue == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    for (;;) {
        lfds_node *old = atomic_load_explicit(&queue->state, memory_order_acquire);
        lfds_node *position = old;
        while (position != NULL && queue->compare(position->value, value, queue->context) <= 0) {
            position = position->next;
        }
        lfds_node *prefix = NULL;
        lfds_status status = clone_chain(&queue->allocations, old, position, &prefix);
        if (status != LFDS_OK) {
            return status;
        }
        lfds_node *tail = prefix;
        while (tail != NULL && tail->next != NULL) {
            tail = tail->next;
        }
        lfds_node *added = node_create(&queue->allocations, value, position);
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

static lfds_buffer_state *buffer_state_create(size_t capacity)
{
    if (capacity > (SIZE_MAX - sizeof(lfds_buffer_state)) / sizeof(void *)) {
        return NULL;
    }
    return calloc(1, sizeof(lfds_buffer_state) + capacity * sizeof(void *));
}

static void buffer_state_register(_Atomic(lfds_buffer_state *) *allocations,
                                  lfds_buffer_state *state)
{
    state->all_next = atomic_load_explicit(allocations, memory_order_relaxed);
    while (!atomic_compare_exchange_weak_explicit(
        allocations, &state->all_next, state, memory_order_release, memory_order_relaxed)) {
    }
}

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

size_t lfds_circular_buffer_size(const lfds_circular_buffer *buffer)
{
    if (buffer == NULL) {
        return 0;
    }
    lfds_buffer_state *state = atomic_load_explicit(&buffer->state, memory_order_acquire);
    return state->count;
}

lfds_deque *lfds_deque_create(void)
{
    lfds_deque *deque = container_create(sizeof(*deque));
    if (deque != NULL) {
        atomic_init(&deque->state, NULL);
        atomic_init(&deque->allocations, NULL);
    }
    return deque;
}

void lfds_deque_destroy(lfds_deque *deque)
{
    if (deque != NULL) {
        nodes_destroy(atomic_load_explicit(&deque->allocations, memory_order_relaxed));
        free(deque);
    }
}

lfds_status lfds_deque_push_front(lfds_deque *deque, void *value)
{
    if (deque == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    lfds_node *node = node_create(&deque->allocations, value, NULL);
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

lfds_status lfds_deque_push_back(lfds_deque *deque, void *value)
{
    if (deque == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    for (;;) {
        lfds_node *old = atomic_load_explicit(&deque->state, memory_order_acquire);
        lfds_node *head = NULL;
        lfds_status status = clone_chain(&deque->allocations, old, NULL, &head);
        if (status != LFDS_OK) {
            return status;
        }
        lfds_node *tail = head;
        while (tail != NULL && tail->next != NULL) {
            tail = tail->next;
        }
        lfds_node *added = node_create(&deque->allocations, value, NULL);
        if (added == NULL) {
            return LFDS_NO_MEMORY;
        }
        append_node(&head, &tail, added);
        if (atomic_compare_exchange_weak_explicit(
                &deque->state, &old, head, memory_order_acq_rel, memory_order_acquire)) {
            return LFDS_OK;
        }
    }
}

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

lfds_status lfds_deque_pop_front(lfds_deque *deque, void **value)
{
    if (deque == NULL || value == NULL) {
        return LFDS_INVALID_ARGUMENT;
    }
    return deque_pop_front(&deque->state, value);
}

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
        lfds_status status = clone_chain(&deque->allocations, old, last, &head);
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

lfds_linked_list *lfds_linked_list_create(lfds_equal_fn equal, void *context)
{
    if (equal == NULL) {
        return NULL;
    }
    lfds_linked_list *list = container_create(sizeof(*list));
    if (list != NULL) {
        atomic_init(&list->state, NULL);
        atomic_init(&list->allocations, NULL);
        list->equal = equal;
        list->context = context;
    }
    return list;
}

void lfds_linked_list_destroy(lfds_linked_list *list)
{
    if (list != NULL) {
        nodes_destroy(atomic_load_explicit(&list->allocations, memory_order_relaxed));
        free(list);
    }
}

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
            node = node_create(&list->allocations, value, NULL);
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
        lfds_status status = clone_chain(&list->allocations, old, target, &prefix);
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
