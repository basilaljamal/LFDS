#include "lfds.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    int values[] = {10, 20, 30};
    void *value = NULL;
    lfds_queue *queue = lfds_queue_create();

    assert(queue != NULL);
    assert(lfds_queue_enqueue(NULL, &values[0]) == LFDS_INVALID_ARGUMENT);
    assert(lfds_queue_dequeue(queue, NULL) == LFDS_INVALID_ARGUMENT);
    assert(lfds_queue_dequeue(queue, &value) == LFDS_EMPTY);

    assert(lfds_queue_enqueue(queue, &values[0]) == LFDS_OK);
    assert(lfds_queue_enqueue(queue, &values[1]) == LFDS_OK);
    assert(lfds_queue_dequeue(queue, &value) == LFDS_OK && value == &values[0]);
    assert(lfds_queue_enqueue(queue, &values[2]) == LFDS_OK);
    assert(lfds_queue_dequeue(queue, &value) == LFDS_OK && value == &values[1]);
    assert(lfds_queue_dequeue(queue, &value) == LFDS_OK && value == &values[2]);
    assert(lfds_queue_dequeue(queue, &value) == LFDS_EMPTY);

    lfds_queue_destroy(queue);
    lfds_queue_destroy(NULL);
    puts("queue tests passed");
    return 0;
}
