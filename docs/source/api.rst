API reference
=============

All declarations are available by including ``lfds.h``.

Status codes
------------

.. c:enum:: lfds_status

   * ``LFDS_OK`` — operation succeeded.
   * ``LFDS_EMPTY`` — no item was available.
   * ``LFDS_FULL`` — a bounded structure has no remaining capacity.
   * ``LFDS_EXISTS`` — the set-like linked list already contains an equal item.
   * ``LFDS_NOT_FOUND`` — a requested hashmap key or list item was absent.
   * ``LFDS_NO_MEMORY`` — an internal allocation failed.
   * ``LFDS_INVALID_ARGUMENT`` — a required argument was null or invalid.

Callback types
--------------

.. c:type:: uint64_t (*lfds_hash_fn)(const void *key, void *context)

   Return the hash for ``key``.

.. c:type:: bool (*lfds_equal_fn)(const void *left, const void *right, void *context)

   Return whether two keys or values are equal.

.. c:type:: int (*lfds_compare_fn)(const void *left, const void *right, void *context)

   Return a negative value, zero, or a positive value when ``left`` is
   respectively less than, equal to, or greater than ``right``.

Containers
----------

The declarations and implementation documentation below are extracted from
the source comments.

.. doxygenindex::
   :project: LFDS
