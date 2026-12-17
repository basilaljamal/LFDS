#ifndef LFDS_H
#define LFDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LFDS_OK = 0,
    LFDS_EMPTY,
    LFDS_FULL,
    LFDS_EXISTS,
    LFDS_NOT_FOUND,
    LFDS_NO_MEMORY,
    LFDS_INVALID_ARGUMENT
} lfds_status;

typedef struct lfds_queue lfds_queue;
typedef struct lfds_stack lfds_stack;
typedef struct lfds_spsc_queue lfds_spsc_queue;
typedef struct lfds_hashmap lfds_hashmap;
typedef struct lfds_priority_queue lfds_priority_queue;
typedef struct lfds_circular_buffer lfds_circular_buffer;
typedef struct lfds_deque lfds_deque;
typedef struct lfds_linked_list lfds_linked_list;

typedef uint64_t (*lfds_hash_fn)(const void *key, void *context);
typedef bool (*lfds_equal_fn)(const void *left, const void *right, void *context);
typedef int (*lfds_compare_fn)(const void *left, const void *right, void *context);

lfds_queue *lfds_queue_create(void);
void lfds_queue_destroy(lfds_queue *queue);
lfds_status lfds_queue_enqueue(lfds_queue *queue, void *value);
lfds_status lfds_queue_dequeue(lfds_queue *queue, void **value);

lfds_stack *lfds_stack_create(void);
void lfds_stack_destroy(lfds_stack *stack);
lfds_status lfds_stack_push(lfds_stack *stack, void *value);
lfds_status lfds_stack_pop(lfds_stack *stack, void **value);

lfds_spsc_queue *lfds_spsc_queue_create(size_t capacity);
void lfds_spsc_queue_destroy(lfds_spsc_queue *queue);
lfds_status lfds_spsc_queue_push(lfds_spsc_queue *queue, void *value);
lfds_status lfds_spsc_queue_pop(lfds_spsc_queue *queue, void **value);

lfds_hashmap *lfds_hashmap_create(size_t initial_capacity,
                                  lfds_hash_fn hash,
                                  lfds_equal_fn equal,
                                  void *context);
void lfds_hashmap_destroy(lfds_hashmap *map);
lfds_status lfds_hashmap_put(lfds_hashmap *map, const void *key, void *value,
                             bool *replaced);
lfds_status lfds_hashmap_get(const lfds_hashmap *map, const void *key, void **value);
lfds_status lfds_hashmap_remove(lfds_hashmap *map, const void *key, void **value);
size_t lfds_hashmap_size(const lfds_hashmap *map);

lfds_priority_queue *lfds_priority_queue_create(lfds_compare_fn compare,
                                                void *context);
void lfds_priority_queue_destroy(lfds_priority_queue *queue);
lfds_status lfds_priority_queue_push(lfds_priority_queue *queue, void *value);
lfds_status lfds_priority_queue_pop(lfds_priority_queue *queue, void **value);
lfds_status lfds_priority_queue_peek(const lfds_priority_queue *queue, void **value);

lfds_circular_buffer *lfds_circular_buffer_create(size_t capacity);
void lfds_circular_buffer_destroy(lfds_circular_buffer *buffer);
lfds_status lfds_circular_buffer_write(lfds_circular_buffer *buffer, void *value);
lfds_status lfds_circular_buffer_read(lfds_circular_buffer *buffer, void **value);
size_t lfds_circular_buffer_size(const lfds_circular_buffer *buffer);

lfds_deque *lfds_deque_create(void);
void lfds_deque_destroy(lfds_deque *deque);
lfds_status lfds_deque_push_front(lfds_deque *deque, void *value);
lfds_status lfds_deque_push_back(lfds_deque *deque, void *value);
lfds_status lfds_deque_pop_front(lfds_deque *deque, void **value);
lfds_status lfds_deque_pop_back(lfds_deque *deque, void **value);

lfds_linked_list *lfds_linked_list_create(lfds_equal_fn equal, void *context);
void lfds_linked_list_destroy(lfds_linked_list *list);
lfds_status lfds_linked_list_add(lfds_linked_list *list, void *value);
lfds_status lfds_linked_list_remove(lfds_linked_list *list, const void *value);
bool lfds_linked_list_contains(const lfds_linked_list *list, const void *value);
size_t lfds_linked_list_size(const lfds_linked_list *list);

#ifdef __cplusplus
}
#endif

#endif
