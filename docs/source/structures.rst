Data structures
===============

Queue
-----

The MPMC queue is FIFO. ``lfds_queue_enqueue`` appends an opaque payload and
``lfds_queue_dequeue`` returns the oldest available payload.

Stack
-----

The MPMC stack is LIFO. Push adds to the top and pop removes the most recently
pushed payload.

SPSC queue
----------

The bounded single-producer/single-consumer queue preserves FIFO order. Its
capacity must be nonzero and less than half of ``SIZE_MAX``. Push reports
``LFDS_FULL`` at capacity.

Hash map
--------

The hash map accepts callbacks for hashing and key equality. ``put`` inserts
or replaces a mapping; the ``replaced`` output indicates whether an equal key
was already present. Keys and values are borrowed pointers. The map does not
copy them or own their memory.

Priority queue
--------------

The priority queue is a min-priority queue: ``pop`` and ``peek`` return a
value that compares smallest according to the supplied comparator. Equal
priority items are permitted; their relative order is unspecified.

Circular buffer
---------------

The circular buffer has a fixed, nonzero capacity and supports multiple
producers and consumers. Reads and writes return ``LFDS_EMPTY`` and
``LFDS_FULL`` instead of blocking. ``lfds_circular_buffer_size`` returns a
point-in-time size.

Deque
-----

The double-ended queue supports front/back insertion and removal. Operations
at either end preserve their expected deque ordering.

Linked list
-----------

The linked list behaves as a set using the supplied equality callback. Adding
an equal value returns ``LFDS_EXISTS``. ``contains`` and ``size`` report the
current snapshot.
