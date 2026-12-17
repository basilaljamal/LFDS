#include "lfds.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    int values[] = {1, 2, 3, 4};
    void *value = NULL;
    lfds_deque *deque = lfds_deque_create();

    assert(deque != NULL);
    assert(lfds_deque_push_front(NULL, &values[0]) == LFDS_INVALID_ARGUMENT);
    assert(lfds_deque_push_back(NULL, &values[0]) == LFDS_INVALID_ARGUMENT);
    assert(lfds_deque_pop_front(deque, NULL) == LFDS_INVALID_ARGUMENT);
    assert(lfds_deque_pop_back(deque, NULL) == LFDS_INVALID_ARGUMENT);
    assert(lfds_deque_pop_front(deque, &value) == LFDS_EMPTY);
    assert(lfds_deque_pop_back(deque, &value) == LFDS_EMPTY);

    assert(lfds_deque_push_front(deque, &values[1]) == LFDS_OK);
    assert(lfds_deque_push_front(deque, &values[0]) == LFDS_OK);
    assert(lfds_deque_push_back(deque, &values[2]) == LFDS_OK);
    assert(lfds_deque_push_back(deque, &values[3]) == LFDS_OK);
    assert(lfds_deque_pop_back(deque, &value) == LFDS_OK && value == &values[3]);
    assert(lfds_deque_pop_front(deque, &value) == LFDS_OK && value == &values[0]);
    assert(lfds_deque_pop_back(deque, &value) == LFDS_OK && value == &values[2]);
    assert(lfds_deque_pop_front(deque, &value) == LFDS_OK && value == &values[1]);
    assert(lfds_deque_pop_front(deque, &value) == LFDS_EMPTY);

    assert(lfds_deque_push_back(deque, &values[0]) == LFDS_OK);
    assert(lfds_deque_pop_back(deque, &value) == LFDS_OK && value == &values[0]);
    assert(lfds_deque_pop_back(deque, &value) == LFDS_EMPTY);
    lfds_deque_destroy(deque);
    lfds_deque_destroy(NULL);
    puts("deque tests passed");
    return 0;
}
