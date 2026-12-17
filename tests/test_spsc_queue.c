#include "lfds.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    int values[] = {1, 2, 3};
    void *value = NULL;
    lfds_spsc_queue *queue;

    assert(lfds_spsc_queue_create(0) == NULL);
    queue = lfds_spsc_queue_create(2);
    assert(queue != NULL);
    assert(lfds_spsc_queue_push(NULL, &values[0]) == LFDS_INVALID_ARGUMENT);
    assert(lfds_spsc_queue_pop(queue, NULL) == LFDS_INVALID_ARGUMENT);
    assert(lfds_spsc_queue_pop(queue, &value) == LFDS_EMPTY);

    assert(lfds_spsc_queue_push(queue, &values[0]) == LFDS_OK);
    assert(lfds_spsc_queue_push(queue, &values[1]) == LFDS_OK);
    assert(lfds_spsc_queue_push(queue, &values[2]) == LFDS_FULL);
    assert(lfds_spsc_queue_pop(queue, &value) == LFDS_OK && value == &values[0]);
    assert(lfds_spsc_queue_push(queue, &values[2]) == LFDS_OK);
    assert(lfds_spsc_queue_pop(queue, &value) == LFDS_OK && value == &values[1]);
    assert(lfds_spsc_queue_pop(queue, &value) == LFDS_OK && value == &values[2]);
    assert(lfds_spsc_queue_pop(queue, &value) == LFDS_EMPTY);

    lfds_spsc_queue_destroy(queue);
    lfds_spsc_queue_destroy(NULL);
    puts("SPSC queue tests passed");
    return 0;
}
