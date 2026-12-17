#include "lfds.h"

#include <assert.h>
#include <stdio.h>

static uint64_t int_hash(const void *key, void *context)
{
    (void)key;
    (void)context;
    return 1;
}

static bool int_equal(const void *left, const void *right, void *context)
{
    (void)context;
    return *(const int *)left == *(const int *)right;
}

int main(void)
{
    int keys[24];
    int equal_key = 7;
    int values[24];
    int replacement = 700;
    void *value = NULL;
    bool replaced = true;
    lfds_hashmap *map;

    assert(lfds_hashmap_create(4, NULL, int_equal, NULL) == NULL);
    assert(lfds_hashmap_create(4, int_hash, NULL, NULL) == NULL);
    map = lfds_hashmap_create(2, int_hash, int_equal, NULL);
    assert(map != NULL);
    assert(lfds_hashmap_put(NULL, &equal_key, &replacement, &replaced) ==
           LFDS_INVALID_ARGUMENT);
    assert(lfds_hashmap_put(map, &equal_key, &replacement, NULL) ==
           LFDS_INVALID_ARGUMENT);
    assert(lfds_hashmap_get(map, &equal_key, NULL) == LFDS_INVALID_ARGUMENT);
    assert(lfds_hashmap_remove(map, &equal_key, NULL) == LFDS_INVALID_ARGUMENT);
    assert(lfds_hashmap_get(map, &equal_key, &value) == LFDS_NOT_FOUND);
    assert(lfds_hashmap_remove(map, &equal_key, &value) == LFDS_NOT_FOUND);
    assert(lfds_hashmap_size(map) == 0);

    for (int i = 0; i < 24; ++i) {
        keys[i] = i;
        values[i] = i * 10;
        replaced = true;
        assert(lfds_hashmap_put(map, &keys[i], &values[i], &replaced) == LFDS_OK);
        assert(!replaced);
    }
    assert(lfds_hashmap_size(map) == 24);
    assert(lfds_hashmap_get(map, &equal_key, &value) == LFDS_OK);
    assert(value == &values[7]);

    replaced = false;
    assert(lfds_hashmap_put(map, &equal_key, &replacement, &replaced) == LFDS_OK);
    assert(replaced);
    assert(lfds_hashmap_size(map) == 24);
    assert(lfds_hashmap_get(map, &keys[7], &value) == LFDS_OK && value == &replacement);

    assert(lfds_hashmap_remove(map, &keys[13], &value) == LFDS_OK);
    assert(value == &values[13]);
    assert(lfds_hashmap_size(map) == 23);
    assert(lfds_hashmap_get(map, &keys[13], &value) == LFDS_NOT_FOUND);
    assert(lfds_hashmap_put(map, &keys[13], &values[13], &replaced) == LFDS_OK);
    assert(!replaced);
    assert(lfds_hashmap_size(map) == 24);

    lfds_hashmap_destroy(map);
    lfds_hashmap_destroy(NULL);
    assert(lfds_hashmap_size(NULL) == 0);
    puts("hashmap tests passed");
    return 0;
}
