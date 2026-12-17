#include "lfds.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    int values[] = {1, 2, 3, 4};
    void *value = NULL;
    lfds_circular_buffer *buffer;

    assert(lfds_circular_buffer_create(0) == NULL);
    buffer = lfds_circular_buffer_create(3);
    assert(buffer != NULL);
    assert(lfds_circular_buffer_write(NULL, &values[0]) == LFDS_INVALID_ARGUMENT);
    assert(lfds_circular_buffer_read(buffer, NULL) == LFDS_INVALID_ARGUMENT);
    assert(lfds_circular_buffer_read(buffer, &value) == LFDS_EMPTY);
    assert(lfds_circular_buffer_size(buffer) == 0);

    assert(lfds_circular_buffer_write(buffer, &values[0]) == LFDS_OK);
    assert(lfds_circular_buffer_write(buffer, &values[1]) == LFDS_OK);
    assert(lfds_circular_buffer_write(buffer, &values[2]) == LFDS_OK);
    assert(lfds_circular_buffer_size(buffer) == 3);
    assert(lfds_circular_buffer_write(buffer, &values[3]) == LFDS_FULL);
    assert(lfds_circular_buffer_read(buffer, &value) == LFDS_OK && value == &values[0]);
    assert(lfds_circular_buffer_write(buffer, &values[3]) == LFDS_OK);
    assert(lfds_circular_buffer_size(buffer) == 3);
    assert(lfds_circular_buffer_read(buffer, &value) == LFDS_OK && value == &values[1]);
    assert(lfds_circular_buffer_read(buffer, &value) == LFDS_OK && value == &values[2]);
    assert(lfds_circular_buffer_read(buffer, &value) == LFDS_OK && value == &values[3]);
    assert(lfds_circular_buffer_read(buffer, &value) == LFDS_EMPTY);
    assert(lfds_circular_buffer_size(buffer) == 0);

    lfds_circular_buffer_destroy(buffer);
    lfds_circular_buffer_destroy(NULL);
    assert(lfds_circular_buffer_size(NULL) == 0);
    puts("circular buffer tests passed");
    return 0;
}
