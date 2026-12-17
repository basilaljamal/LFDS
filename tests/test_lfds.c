#include "lfds.h"

#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>

#define THREADS 4
#define ITEMS_PER_THREAD 100
#define ITEM_COUNT (THREADS * ITEMS_PER_THREAD)

typedef struct {
    lfds_queue *queue;
    int *items;
    int thread_index;
} producer_args;

typedef struct {
    lfds_queue *queue;
    int *items;
    _Atomic int *seen;
    _Atomic int *consumed;
} consumer_args;

static bool int_equal(const void *left, const void *right, void *context)
{
    (void)context;
    return *(const int *)left == *(const int *)right;
}

static uint64_t int_hash(const void *key, void *context)
{
    (void)context;
    return (uint64_t)*(const int *)key;
}

static int int_compare(const void *left, const void *right, void *context)
{
    (void)context;
    int a = *(const int *)left;
    int b = *(const int *)right;
    return (a > b) - (a < b);
}

static void test_queue_and_stack(void)
{
    int a = 1, b = 2, c = 3;
    void *value = NULL;
    lfds_queue *queue = lfds_queue_create();
    assert(queue != NULL);
    assert(lfds_queue_enqueue(queue, &a) == LFDS_OK);
    assert(lfds_queue_enqueue(queue, &b) == LFDS_OK);
    assert(lfds_queue_dequeue(queue, &value) == LFDS_OK && value == &a);
    assert(lfds_queue_dequeue(queue, &value) == LFDS_OK && value == &b);
    assert(lfds_queue_dequeue(queue, &value) == LFDS_EMPTY);
    lfds_queue_destroy(queue);

    lfds_stack *stack = lfds_stack_create();
    assert(stack != NULL);
    assert(lfds_stack_push(stack, &a) == LFDS_OK);
    assert(lfds_stack_push(stack, &b) == LFDS_OK);
    assert(lfds_stack_pop(stack, &value) == LFDS_OK && value == &b);
    assert(lfds_stack_push(stack, &c) == LFDS_OK);
    assert(lfds_stack_pop(stack, &value) == LFDS_OK && value == &c);
    assert(lfds_stack_pop(stack, &value) == LFDS_OK && value == &a);
    lfds_stack_destroy(stack);
}

static void test_rings(void)
{
    int a = 4, b = 5, c = 6;
    void *value = NULL;
    lfds_spsc_queue *spsc = lfds_spsc_queue_create(2);
    assert(spsc != NULL);
    assert(lfds_spsc_queue_push(spsc, &a) == LFDS_OK);
    assert(lfds_spsc_queue_push(spsc, &b) == LFDS_OK);
    assert(lfds_spsc_queue_push(spsc, &c) == LFDS_FULL);
    assert(lfds_spsc_queue_pop(spsc, &value) == LFDS_OK && value == &a);
    assert(lfds_spsc_queue_push(spsc, &c) == LFDS_OK);
    assert(lfds_spsc_queue_pop(spsc, &value) == LFDS_OK && value == &b);
    assert(lfds_spsc_queue_pop(spsc, &value) == LFDS_OK && value == &c);
    lfds_spsc_queue_destroy(spsc);

    lfds_circular_buffer *buffer = lfds_circular_buffer_create(2);
    assert(buffer != NULL);
    assert(lfds_circular_buffer_write(buffer, &a) == LFDS_OK);
    assert(lfds_circular_buffer_write(buffer, &b) == LFDS_OK);
    assert(lfds_circular_buffer_write(buffer, &c) == LFDS_FULL);
    assert(lfds_circular_buffer_read(buffer, &value) == LFDS_OK && value == &a);
    assert(lfds_circular_buffer_write(buffer, &c) == LFDS_OK);
    assert(lfds_circular_buffer_read(buffer, &value) == LFDS_OK && value == &b);
    assert(lfds_circular_buffer_read(buffer, &value) == LFDS_OK && value == &c);
    assert(lfds_circular_buffer_size(buffer) == 0);
    lfds_circular_buffer_destroy(buffer);
}

static void test_hashmap(void)
{
    int key = 7, equal_key = 7, other_key = 8;
    int first = 10, second = 11;
    void *value = NULL;
    bool replaced = false;
    lfds_hashmap *map = lfds_hashmap_create(4, int_hash, int_equal, NULL);
    assert(map != NULL);
    assert(lfds_hashmap_put(map, &key, &first, &replaced) == LFDS_OK && !replaced);
    assert(lfds_hashmap_get(map, &equal_key, &value) == LFDS_OK && value == &first);
    assert(lfds_hashmap_put(map, &equal_key, &second, &replaced) == LFDS_OK && replaced);
    assert(lfds_hashmap_size(map) == 1);
    assert(lfds_hashmap_get(map, &key, &value) == LFDS_OK && value == &second);
    assert(lfds_hashmap_remove(map, &other_key, &value) == LFDS_NOT_FOUND);
    assert(lfds_hashmap_remove(map, &key, &value) == LFDS_OK && value == &second);
    assert(lfds_hashmap_size(map) == 0);
    lfds_hashmap_destroy(map);
}

static void test_priority_and_deque(void)
{
    int a = 9, b = 2, c = 5;
    void *value = NULL;
    lfds_priority_queue *priority = lfds_priority_queue_create(int_compare, NULL);
    assert(priority != NULL);
    assert(lfds_priority_queue_push(priority, &a) == LFDS_OK);
    assert(lfds_priority_queue_push(priority, &b) == LFDS_OK);
    assert(lfds_priority_queue_push(priority, &c) == LFDS_OK);
    assert(lfds_priority_queue_peek(priority, &value) == LFDS_OK && value == &b);
    assert(lfds_priority_queue_pop(priority, &value) == LFDS_OK && value == &b);
    assert(lfds_priority_queue_pop(priority, &value) == LFDS_OK && value == &c);
    assert(lfds_priority_queue_pop(priority, &value) == LFDS_OK && value == &a);
    lfds_priority_queue_destroy(priority);

    lfds_deque *deque = lfds_deque_create();
    assert(deque != NULL);
    assert(lfds_deque_push_back(deque, &a) == LFDS_OK);
    assert(lfds_deque_push_front(deque, &b) == LFDS_OK);
    assert(lfds_deque_push_back(deque, &c) == LFDS_OK);
    assert(lfds_deque_pop_back(deque, &value) == LFDS_OK && value == &c);
    assert(lfds_deque_pop_front(deque, &value) == LFDS_OK && value == &b);
    assert(lfds_deque_pop_back(deque, &value) == LFDS_OK && value == &a);
    lfds_deque_destroy(deque);
}

static void test_linked_list(void)
{
    int a = 1, b = 2, same_a = 1;
    lfds_linked_list *list = lfds_linked_list_create(int_equal, NULL);
    assert(list != NULL);
    assert(lfds_linked_list_add(list, &a) == LFDS_OK);
    assert(lfds_linked_list_add(list, &b) == LFDS_OK);
    assert(lfds_linked_list_add(list, &same_a) == LFDS_EXISTS);
    assert(lfds_linked_list_contains(list, &same_a));
    assert(lfds_linked_list_size(list) == 2);
    assert(lfds_linked_list_remove(list, &same_a) == LFDS_OK);
    assert(!lfds_linked_list_contains(list, &a));
    assert(lfds_linked_list_remove(list, &a) == LFDS_NOT_FOUND);
    lfds_linked_list_destroy(list);
}

static void *produce_items(void *opaque)
{
    producer_args *args = opaque;
    int first = args->thread_index * ITEMS_PER_THREAD;
    for (int i = first; i < first + ITEMS_PER_THREAD; ++i) {
        assert(lfds_queue_enqueue(args->queue, &args->items[i]) == LFDS_OK);
    }
    return NULL;
}

static void *consume_items(void *opaque)
{
    consumer_args *args = opaque;
    while (atomic_load_explicit(args->consumed, memory_order_relaxed) < ITEM_COUNT) {
        void *value = NULL;
        if (lfds_queue_dequeue(args->queue, &value) == LFDS_OK) {
            int *item = value;
            ptrdiff_t index = item - args->items;
            assert(index >= 0 && index < ITEM_COUNT);
            atomic_fetch_add_explicit(&args->seen[index], 1, memory_order_relaxed);
            atomic_fetch_add_explicit(args->consumed, 1, memory_order_relaxed);
        }
    }
    return NULL;
}

static void test_concurrent_queue(void)
{
    lfds_queue *queue = lfds_queue_create();
    int items[ITEM_COUNT];
    _Atomic int seen[ITEM_COUNT];
    _Atomic int consumed = 0;
    pthread_t producers[THREADS];
    pthread_t consumers[THREADS];
    producer_args producer_data[THREADS];
    consumer_args consumer_data = {queue, items, seen, &consumed};

    assert(queue != NULL);
    for (int i = 0; i < ITEM_COUNT; ++i) {
        items[i] = i;
        atomic_init(&seen[i], 0);
    }
    for (int i = 0; i < THREADS; ++i) {
        producer_data[i] = (producer_args){queue, items, i};
        assert(pthread_create(&producers[i], NULL, produce_items, &producer_data[i]) == 0);
        assert(pthread_create(&consumers[i], NULL, consume_items, &consumer_data) == 0);
    }
    for (int i = 0; i < THREADS; ++i) {
        assert(pthread_join(producers[i], NULL) == 0);
    }
    for (int i = 0; i < THREADS; ++i) {
        assert(pthread_join(consumers[i], NULL) == 0);
    }
    assert(atomic_load_explicit(&consumed, memory_order_relaxed) == ITEM_COUNT);
    for (int i = 0; i < ITEM_COUNT; ++i) {
        assert(atomic_load_explicit(&seen[i], memory_order_relaxed) == 1);
    }
    lfds_queue_destroy(queue);
}

int main(void)
{
    test_queue_and_stack();
    test_rings();
    test_hashmap();
    test_priority_and_deque();
    test_linked_list();
    test_concurrent_queue();
    puts("all tests passed");
    return 0;
}
