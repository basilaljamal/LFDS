#include "lfds.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    int values[] = {10, 20, 30};
    void *value = NULL;
    lfds_stack *stack = lfds_stack_create();

    assert(stack != NULL);
    assert(lfds_stack_push(NULL, &values[0]) == LFDS_INVALID_ARGUMENT);
    assert(lfds_stack_pop(stack, NULL) == LFDS_INVALID_ARGUMENT);
    assert(lfds_stack_pop(stack, &value) == LFDS_EMPTY);

    assert(lfds_stack_push(stack, &values[0]) == LFDS_OK);
    assert(lfds_stack_push(stack, &values[1]) == LFDS_OK);
    assert(lfds_stack_pop(stack, &value) == LFDS_OK && value == &values[1]);
    assert(lfds_stack_push(stack, &values[2]) == LFDS_OK);
    assert(lfds_stack_pop(stack, &value) == LFDS_OK && value == &values[2]);
    assert(lfds_stack_pop(stack, &value) == LFDS_OK && value == &values[0]);
    assert(lfds_stack_pop(stack, &value) == LFDS_EMPTY);

    lfds_stack_destroy(stack);
    lfds_stack_destroy(NULL);
    puts("stack tests passed");
    return 0;
}
