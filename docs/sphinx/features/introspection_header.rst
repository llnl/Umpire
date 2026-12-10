.. _introspection_header:

==========================
Header-Based Introspection
==========================
For build commands and a step-by-step example, see the
:doc:`../cookbook/introspection_header` recipe.

By default, Umpire tracks every allocation in a global allocation map so that
introspection queries like :func:`umpire::Allocator::getSize` can be answered
for any pointer. Maintaining this map adds overhead to every allocate and
deallocate call, which can be significant for cheap HOST allocations.

Building Umpire with header-based introspection replaces the allocation map
with a small header stored directly in front of each allocation. Each
allocation is padded by ``umpire::util::allocation_header_size`` bytes (one
``alignof(std::max_align_t)``-aligned block, 32 bytes on typical 64-bit
platforms), and the header holding the size and owning allocator is written at
the start of the padded block. Introspection queries then read the header in
constant time, with no locks and no global data structure.

Build Configuration
-------------------
Header-based introspection is enabled with:

- ``cmake ... -DUMPIRE_ENABLE_INTROSPECTION_HEADER=On ...``

This is a compile-time option: when it is enabled, the allocation map is not
used, and the two mechanisms can never be active at the same time.

.. warning::
    Header-based introspection requires that all memory provided by Umpire
    can be read from the host, since headers are written and read directly.
    Builds using memory resources that are not host-accessible (for example
    device memory) are not supported with this option. It is also
    incompatible with ``UMPIRE_ENABLE_BACKTRACE``, which stores per-allocation
    backtraces in the allocation map. CMake also rejects combinations with
    ``UMPIRE_ENABLE_IPC_SHARED_MEMORY`` or ``UMPIRE_ENABLE_MPI3_SHARED_MEMORY``:
    the pointers stored in a header are process-local and cannot be shared
    between processes. MPI itself is supported with both shared-memory
    resources disabled.

.. warning::
    Replay is not supported when ``UMPIRE_ENABLE_INTROSPECTION_HEADER`` is
    enabled. Build with this option off to use Replay. The ``replay_tests``
    integration test is expected to fail in header mode; header-mode CI
    explicitly excludes it.

Supported Queries
-----------------
The following work as usual, for base pointers returned by
:func:`umpire::Allocator::allocate`:

- :func:`umpire::Allocator::getSize` and :func:`umpire::ResourceManager::getSize`
- :func:`umpire::ResourceManager::getAllocator` for a known tracked base pointer
- ``ResourceManager::getAllocationMetadata`` and ``getAllocationRecord``
  return caller-owned snapshots
- Operations on base pointers: ``copy``, ``memset``, ``reallocate``, ``move``
- The per-allocator counters :func:`umpire::Allocator::getCurrentSize`,
  ``getHighWatermark``, ``getActualSize``, and ``getAllocationCount``, which
  are maintained independently of the allocation map
- The error when deallocating a pointer with the wrong Allocator
- Zero-byte allocations

Metadata Snapshots
------------------
``getAllocationMetadata(ptr)`` returns just the base pointer, requested size,
and owning strategy. It reads the header directly in constant time, with no
allocation registry or synchronization. Each caller owns its result, so nested
queries cannot overwrite metadata held by an operation:

.. code-block:: c++

    auto metadata = rm.getAllocationMetadata(ptr);
    auto record = rm.getAllocationRecord(ptr);
    // Further queries do not change metadata.size or record.size.

``getAllocationRecord`` returns an ``AllocationRecord`` by value; names and
backtraces are unavailable in header mode. Neither snapshot extends the lifetime
of the allocation or strategy, and snapshots do not update after reallocation.
The pointer-returning ``findAllocationRecord`` throws in header mode; replace
calls to it with a snapshot query and use ``record.size`` instead of
``record->size``. Its behavior in allocation-map builds is unchanged.

Ownership Probing
-----------------
General ownership probing is initially unsupported in header mode. In C++,
``hasAllocator(nullptr)`` returns false, but every non-null call throws an
``umpire::runtime_error`` before reading memory, including calls with a valid
Umpire pointer. The C ``umpire_resourcemanager_has_allocator`` function and
Fortran ``has_allocator`` binding are unavailable in header builds. Default
allocation-map builds retain their existing ownership-query behavior.

Code that uses ownership probing to choose between Umpire and another allocator
must retain ownership information itself or keep header mode disabled. A
pointer's presumed header cannot safely establish ownership: external memory
may have no readable storage before the pointer. Header-mode size, allocator,
and snapshot queries require known live tracked base pointers; they must not
be used to probe external, untracked, or freed pointers. No ownership registry
is maintained in this mode. Deallocation also requires a live pointer; header
mode cannot reliably diagnose use-after-free or double-free.

Unsupported Queries
-------------------
The following functionality is unavailable in header mode. Passing an interior,
external, untracked, or freed pointer to a header lookup violates its precondition
and may access invalid memory; an exception is not guaranteed. APIs explicitly
disabled in this mode throw an ``umpire::runtime_error`` or return empty results:

- Looking up a pointer offset into an allocation (only base pointers can be
  found from a header)
- :func:`umpire::get_allocator_records` and
  :func:`umpire::print_allocator_records` (including the per-allocation leak
  report at shutdown; the total leaked bytes are still reported)
- ``umpire::pointer_overlaps`` and ``umpire::pointer_contains``
- Registering external allocations with
  :func:`umpire::ResourceManager::registerAllocation`
- Allocation names passed to ``allocate(name, size)`` are not retained
- ``hasAllocator`` for non-null pointers and the pointer-returning
  ``findAllocationRecord`` (see the migration guidance above)

.. note::
    Because the user pointer is shifted past the header,
    :class:`umpire::strategy::AlignedAllocator` and pools configured with a
    larger alignment cannot guarantee user-pointer alignments larger than
    ``alignof(std::max_align_t)`` in this mode, and
    :class:`umpire::strategy::FixedPool` object sizes must account for
    ``umpire::util::allocation_header_size`` bytes of padding per object.
    Headers are read and written safely even when a strategy (such as a
    monotonic allocator) returns unaligned storage; the header does not add
    an alignment guarantee to that strategy.

Example
-------
The introspection calls available in this mode are shown below:

.. literalinclude:: ../../../examples/introspection_header.cpp
   :start-after: _sphinx_tag_tut_header_alloc_start
   :end-before: _sphinx_tag_tut_header_alloc_end
   :language: C++

.. literalinclude:: ../../../examples/introspection_header.cpp
   :start-after: _sphinx_tag_tut_header_query_start
   :end-before: _sphinx_tag_tut_header_query_end
   :language: C++

.. literalinclude:: ../../../examples/introspection_header.cpp
   :start-after: _sphinx_tag_tut_header_stats_start
   :end-before: _sphinx_tag_tut_header_stats_end
   :language: C++

The complete example is included below:

.. literalinclude:: ../../../examples/introspection_header.cpp

Performance
-----------
The ``introspection_header_benchmarks`` benchmark (built when
``UMPIRE_ENABLE_BENCHMARKS`` is on) compares the allocation map and the
allocation header mechanisms directly in one binary, and measures the
end-to-end allocate/getSize/deallocate path with whichever mechanism the
build was configured to use. Comparing its output between a default build
and a ``UMPIRE_ENABLE_INTROSPECTION_HEADER=On`` build shows the overhead
saved on the allocation path.

If introspection is not needed at all for an Allocator, it can also be
disabled per-allocator at runtime; see :doc:`../cookbook/no_introspection`.
