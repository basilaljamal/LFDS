# LFDS

LFDS is a headless C11 library of concurrent data structures. Payloads are
stored as opaque pointers; containers never allocate, copy, or free payloads.

## Structures

- MPMC queue and stack
- SPSC queue
- Hash map with caller-provided hash and equality callbacks
- Min-priority queue with a caller-provided comparator
- Bounded MPMC circular buffer
- Double-ended queue
- Set-like linked list with caller-provided equality

The queue, stack, priority queue, deque, linked list, and hash map publish
immutable states using C11 atomic compare-and-exchange. This keeps readers and
writers safe without a separate reclamation scheme. Mutating these structures
copies state, so writes may take linear time and memory use grows until
destruction. This is a correctness-first implementation, not a low-latency
production algorithm. The SPSC queue uses a bounded ring; the circular buffer
uses an atomic snapshot and is bounded.

Atomic publication is lock-free when the platform implements the used C11
atomics lock-free. Operations that allocate memory are not strictly
lock-free, because the platform's allocator may block or fail.

## Ownership and concurrency

Containers own their internal nodes and state snapshots, but never own payloads.
Because old immutable states remain available to concurrent readers, a payload
must remain valid until its container is destroyed. Destroy a container only
after all threads have stopped accessing it.

The SPSC queue requires exactly one thread to call `push` and exactly one
thread to call `pop`. Its capacity must be nonzero and less than half of
`SIZE_MAX`. The circular buffer supports multiple producers and consumers.
Both ring structures report `LFDS_FULL`/`LFDS_EMPTY` rather than blocking.
Hash, equality, and comparison callbacks may run concurrently and therefore
must be safe for concurrent calls. Keys that compare equal must produce the
same hash value.

The hash map replaces the value for an equal key on `put`; `replaced` reports
whether a prior mapping existed. The priority queue returns the smallest value
according to its comparator. The linked list is a set: adding an equal value
returns `LFDS_EXISTS`.

All output parameters must be non-null. Operations return `LFDS_INVALID_ARGUMENT`
for invalid arguments and `LFDS_NO_MEMORY` if internal allocation fails.

## Build and test

```sh
make
make test
```

`make` creates both `lib/liblfds.a` (static) and `lib/liblfds.so` (shared).
Include `lfds.h` and link with `-Llib -llfds`; for example:

```sh
cc -Iinclude app.c -Llib -llfds -o app
```

The API is declared in [`include/lfds.h`](include/lfds.h).
