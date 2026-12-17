Getting started
===============

Requirements
------------

* A C11-compatible compiler
* GNU Make
* Sphinx 7 or newer to build the documentation

Build
-----

From the repository root:

.. code-block:: console

   make
   make test

The static library is ``lib/liblfds.a`` and the shared library is
``lib/liblfds.so``. Include the public header and link with ``-Llib -llfds``:

.. code-block:: console

   cc -std=c11 -Iinclude app.c -Llib -llfds -o app

For static linking, replace ``-llfds`` with ``lib/liblfds.a``. The tests link
against the static library.

Basic example
-------------

.. code-block:: c

   #include "lfds.h"

   int main(void)
   {
       int first = 10;
       int second = 20;
       void *value = NULL;
       lfds_queue *queue = lfds_queue_create();
       if (queue == NULL) {
           return 1;
       }

       if (lfds_queue_enqueue(queue, &first) != LFDS_OK ||
           lfds_queue_enqueue(queue, &second) != LFDS_OK ||
           lfds_queue_dequeue(queue, &value) != LFDS_OK) {
           lfds_queue_destroy(queue);
           return 1;
       }

       /* value points to first; payload ownership remains with the caller. */
       lfds_queue_destroy(queue);
       return 0;
   }

Concurrency and ownership
-------------------------

The queue, stack, priority queue, deque, linked list, and hash map publish
immutable states using C11 atomic compare-and-exchange. They retain old
snapshots until destruction, avoiding a separate node-reclamation mechanism at
the cost of extra memory and potentially linear-time writes. The bounded SPSC
queue uses a ring; the bounded circular buffer uses atomic snapshots.

Operations that allocate memory are not strictly lock-free: the system
allocator may block or fail. The atomic publication step is lock-free only on
platforms where the relevant C11 atomics are lock-free.

Containers own their internal allocations, but never own payloads. Keep every
payload valid for as long as it may be read, and destroy a container only after
all threads have stopped accessing it.

The SPSC queue requires exactly one producer and one consumer. The circular
buffer supports multiple producers and consumers. Hash, equality, and
comparison callbacks may execute concurrently and must be safe for concurrent
calls. Equal hashmap keys must produce the same hash.

Errors and empty/full results
-----------------------------

Operations return ``LFDS_INVALID_ARGUMENT`` for invalid required pointers,
``LFDS_NO_MEMORY`` when an internal allocation fails, ``LFDS_EMPTY`` when a
removal/read operation has no item, and ``LFDS_FULL`` when a bounded queue
cannot accept another item. Hash map operations can return ``LFDS_NOT_FOUND``;
adding an equal item to the linked list returns ``LFDS_EXISTS``.
