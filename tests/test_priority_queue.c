#include "lfds.h"

#include <assert.h>
#include <stdio.h>

static int int_compare(const void *left, const void *right, void *context)
{
    (void)context;
    int a = *(const int *)left;
    int b = *(const int *)right;
    return (a > b) - (a < b);
}

int main(void)
{
    int values[] = {9, -2, 5, 5, 0};
    int expected[] = {-2, 0, 5, 5, 9};
    void *value = NULL;
    lfds_priority_queue *queue;

    assert(lfds_priority_queue_create(NULL, NULL) == NULL);
    queue = lfds_priority_queue_create(int_compare, NULL);
    assert(queue != NULL);
    assert(lfds_priority_queue_push(NULL, &values[0]) == LFDS_INVALID_ARGUMENT);
    assert(lfds_priority_queue_pop(queue, NULL) == LFDS_INVALID_ARGUMENT);
    assert(lfds_priority_queue_peek(queue, NULL) == LFDS_INVALID_ARGUMENT);
    assert(lfds_priority_queue_pop(queue, &value) == LFDS_EMPTY);
    assert(lfds_priority_queue_peek(queue, &value) == LFDS_EMPTY);

    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        assert(lfds_priority_queue_push(queue, &values[i]) == LFDS_OK);
    }
    assert(lfds_priority_queue_peek(queue, &value) == LFDS_OK);
    assert(*(int *)value == expected[0]);

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
        assert(lfds_priority_queue_pop(queue, &value) == LFDS_OK);
        assert(*(int *)value == expected[i]);
    }
    assert(lfds_priority_queue_pop(queue, &value) == LFDS_EMPTY);

    lfds_priority_queue_destroy(queue);
    lfds_priority_queue_destroy(NULL);
    puts("priority queue tests passed");
    return 0;
}
