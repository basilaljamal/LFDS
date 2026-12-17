/** @file hashmap.c
 * Lock-free hashmap operations using immutable table snapshots.
 */
#include "lfds_internal.h"

/** One occupied or vacant slot in a hashmap state. */
typedef struct {
    void *key;
    void *value;
    uint64_t hash;
    bool occupied;
} lfds_map_entry;

/** Immutable table snapshot; updates publish a newly allocated snapshot. */
typedef struct lfds_map_state {
    size_t count;
    size_t capacity;
    struct lfds_map_state *all_next;
    lfds_map_entry entries[];
} lfds_map_state;

/** Hash callbacks, current table snapshot, and retained snapshots. */
struct lfds_hashmap {
    _Atomic(lfds_map_state *) state;
    _Atomic(lfds_map_state *) allocations;
    lfds_hash_fn hash;
    lfds_equal_fn equal;
    void *context;
};

/**
 * Allocate an empty table snapshot with the requested slot count.
 *
 * @param capacity Number of entries to reserve.
 * @return The new state, or NULL if the size overflows or allocation fails.
 */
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

/** Register an immutable state so it can be reclaimed with its map. */
static void map_state_register(_Atomic(lfds_map_state *) *allocations,
                               lfds_map_state *state)
{
    state->all_next = atomic_load_explicit(allocations, memory_order_relaxed);
    while (!atomic_compare_exchange_weak_explicit(
        allocations, &state->all_next, state, memory_order_release, memory_order_relaxed)) {
    }
}

/**
 * Find a key's slot using linear probing.
 *
 * @param state Table snapshot to search.
 * @param hash Precomputed key hash.
 * @param key Key to locate.
 * @param equal Equality callback.
 * @param context Callback context.
 * @param found Receives whether an equal key exists.
 * @return Matching or vacant slot index, or capacity if the table has no slot.
 */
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

/** Find the next vacant slot for reinserting an existing entry. */
static size_t map_find_empty_slot(const lfds_map_state *state, uint64_t hash)
{
    size_t index = (size_t)hash & (state->capacity - 1);
    while (state->entries[index].occupied) {
        index = (index + 1) & (state->capacity - 1);
    }
    return index;
}

/**
 * Reinsert occupied entries into a destination snapshot.
 *
 * @param destination Table receiving the entries.
 * @param source Table being copied.
 * @param skip Source slot to omit, or SIZE_MAX to copy all entries.
 */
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

/**
 * Create an empty hashmap.
 *
 * The capacity is rounded up to a power of two with a minimum of eight slots.
 *
 * @param initial_capacity Requested initial slot count.
 * @param hash Callback used to hash keys.
 * @param equal Callback used to compare keys.
 * @param context Context passed to both callbacks.
 * @return The new map, or NULL for invalid callbacks or allocation failure.
 */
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

/**
 * Destroy a hashmap and all internal table snapshots.
 *
 * @param map Map to destroy; NULL is accepted.
 */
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

/**
 * Insert a key/value pair or replace the value associated with a key.
 *
 * Keys and values are stored as caller-owned pointers and are not freed.
 *
 * @param map Map to modify.
 * @param key Key to insert or update.
 * @param value Value to associate with key.
 * @param replaced Receives true if an existing key was updated.
 * @return LFDS_OK, LFDS_NO_MEMORY, or LFDS_INVALID_ARGUMENT.
 */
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

/**
 * Retrieve the value associated with a key.
 *
 * @param map Map to search.
 * @param key Key to find.
 * @param value Receives the associated value on success.
 * @return LFDS_OK, LFDS_NOT_FOUND, or LFDS_INVALID_ARGUMENT.
 */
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

/**
 * Remove a key/value pair and optionally return its value.
 *
 * @param map Map to modify.
 * @param key Key to remove.
 * @param value Receives the removed value on success.
 * @return LFDS_OK, LFDS_NOT_FOUND, or LFDS_INVALID_ARGUMENT; may also return
 *         LFDS_NO_MEMORY if a replacement table cannot be allocated.
 */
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

/**
 * Return the number of entries in a hashmap snapshot.
 *
 * @param map Map to inspect.
 * @return Entry count, or zero when map is NULL.
 */
size_t lfds_hashmap_size(const lfds_hashmap *map)
{
    if (map == NULL) {
        return 0;
    }
    lfds_map_state *state = atomic_load_explicit(&map->state, memory_order_acquire);
    return state->count;
}
