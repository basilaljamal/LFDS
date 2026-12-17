LFDS
====

LFDS is a headless C11 library of concurrent data structures. It stores opaque
``void *`` payloads; containers do not copy, allocate, or free payloads.

.. toctree::
   :maxdepth: 2
   :caption: Documentation

   getting-started
   structures
   api

Overview
--------

The library provides:

* MPMC queue and stack
* SPSC queue
* Hash map with caller-defined hashing and equality
* Min-priority queue with a caller-defined comparison
* Bounded MPMC circular buffer
* Double-ended queue
* Set-like linked list

The API is declared in ``include/lfds.h``. Use ``make`` to create static and
shared libraries, ``make test`` to run the test suites, and ``make docs`` to
build this documentation.
