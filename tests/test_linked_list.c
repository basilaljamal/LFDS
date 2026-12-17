#include "lfds.h"

#include <assert.h>
#include <stdio.h>

static bool int_equal(const void *left, const void *right, void *context)
{
    (void)context;
    return *(const int *)left == *(const int *)right;
}

int main(void)
{
    int values[] = {1, 2, 3};
    int equal_two = 2;
    int absent = 99;
    lfds_linked_list *list;

    assert(lfds_linked_list_create(NULL, NULL) == NULL);
    list = lfds_linked_list_create(int_equal, NULL);
    assert(list != NULL);
    assert(lfds_linked_list_add(NULL, &values[0]) == LFDS_INVALID_ARGUMENT);
    assert(lfds_linked_list_remove(NULL, &values[0]) == LFDS_INVALID_ARGUMENT);
    assert(!lfds_linked_list_contains(NULL, &values[0]));
    assert(lfds_linked_list_size(NULL) == 0);
    assert(lfds_linked_list_size(list) == 0);
    assert(!lfds_linked_list_contains(list, &values[0]));
    assert(lfds_linked_list_remove(list, &absent) == LFDS_NOT_FOUND);

    assert(lfds_linked_list_add(list, &values[0]) == LFDS_OK);
    assert(lfds_linked_list_add(list, &values[1]) == LFDS_OK);
    assert(lfds_linked_list_add(list, &values[2]) == LFDS_OK);
    assert(lfds_linked_list_size(list) == 3);
    assert(lfds_linked_list_contains(list, &equal_two));
    assert(lfds_linked_list_add(list, &equal_two) == LFDS_EXISTS);
    assert(lfds_linked_list_size(list) == 3);

    assert(lfds_linked_list_remove(list, &equal_two) == LFDS_OK);
    assert(!lfds_linked_list_contains(list, &values[1]));
    assert(lfds_linked_list_size(list) == 2);
    assert(lfds_linked_list_remove(list, &values[2]) == LFDS_OK);
    assert(lfds_linked_list_remove(list, &values[0]) == LFDS_OK);
    assert(lfds_linked_list_size(list) == 0);
    assert(lfds_linked_list_remove(list, &values[0]) == LFDS_NOT_FOUND);

    lfds_linked_list_destroy(list);
    lfds_linked_list_destroy(NULL);
    puts("linked list tests passed");
    return 0;
}
