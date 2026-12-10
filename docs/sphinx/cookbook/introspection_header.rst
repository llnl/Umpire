.. _recipe_introspection_header:

====================================
Use Headers for Faster Introspection
====================================

Use this recipe when your application needs allocation sizes, owning allocators,
and usage counters, but the cost of maintaining Umpire's allocation map matters.
Header mode stores a small amount of metadata immediately before each tracked
allocation. Queries on known live base pointers read that header directly in
constant time.

Enable Header Mode
------------------

From the Umpire source directory, configure a separate build with headers enabled
and the incompatible options disabled:

.. code-block:: console

   cmake -S . -B build-header \
     -DCMAKE_BUILD_TYPE=Release \
     -DUMPIRE_ENABLE_INTROSPECTION_HEADER=ON \
     -DUMPIRE_ENABLE_IPC_SHARED_MEMORY=OFF \
     -DUMPIRE_ENABLE_MPI3_SHARED_MEMORY=OFF \
     -DUMPIRE_ENABLE_BACKTRACE=OFF \
     -DENABLE_EXAMPLES=ON \
     -DUMPIRE_ENABLE_EXAMPLES=ON
   cmake --build build-header --target recipe_introspection_header
   ./build-header/bin/recipe_introspection_header

This is a build-time choice for the Umpire library, not a runtime setting on an
Allocator. Rebuild your application against this Umpire build and its matching
headers. To return to allocation-map introspection, build Umpire with
``UMPIRE_ENABLE_INTROSPECTION_HEADER=OFF``.

.. warning::
   Header mode cannot be used with IPC or MPI3 shared-memory resources. Headers
   contain process-local pointers, so sharing them between processes is unsafe.
   CMake rejects these combinations. MPI itself can still be enabled if both
   shared-memory options above remain off.

.. warning::
   Use only host-accessible memory resources in a header-mode build. Umpire reads
   and writes headers on the host; device-only memory is unsupported.

Allocate and Query Memory
-------------------------

Create a HOST-backed pool with introspection enabled, which is the default.
Umpire adds and removes the header automatically; request only the bytes your
application needs and deallocate the pointer it returns:

.. literalinclude:: ../../../examples/cookbook/recipe_introspection_header.cpp
   :start-after: _sphinx_tag_recipe_header_allocate_start
   :end-before: _sphinx_tag_recipe_header_allocate_end
   :language: C++

Size and allocator queries use the same APIs as an allocation-map build.
``getAllocationMetadata`` returns a small value containing the base pointer,
requested size, and owning strategy:

.. literalinclude:: ../../../examples/cookbook/recipe_introspection_header.cpp
   :start-after: _sphinx_tag_recipe_header_query_start
   :end-before: _sphinx_tag_recipe_header_query_end
   :language: C++

The pool's counters still report requested bytes and allocation counts. The
header padding is not included in ``getSize`` or ``getCurrentSize``:

.. literalinclude:: ../../../examples/cookbook/recipe_introspection_header.cpp
   :start-after: _sphinx_tag_recipe_header_counters_start
   :end-before: _sphinx_tag_recipe_header_counters_end
   :language: C++

.. note::
   Keep introspection enabled on allocators whose pointers you want to query.
   Passing ``false`` to ``makeAllocator<Strategy, false>`` disables introspection
   for that allocator, including headers; see :doc:`no_introspection`.

Pointer Requirements and Limitations
------------------------------------

.. warning::
   Ownership probing is currently unsupported. In header mode, C++
   ``hasAllocator`` throws for every non-null pointer, even a valid Umpire
   allocation; ``hasAllocator(nullptr)`` returns false. The C
   ``umpire_resourcemanager_has_allocator`` function and Fortran
   ``has_allocator`` binding are unavailable in this mode.

   Use ``getAllocator(ptr)`` only when you already know that ``ptr`` is a live,
   tracked Umpire base pointer. It cannot safely decide whether an arbitrary
   pointer belongs to Umpire. Code that chooses between Umpire and another
   allocator must retain its own ownership information or use allocation-map
   mode.

.. warning::
   Header queries require the exact base pointer returned by a tracked
   allocation. Do not query interior pointers, external or untracked memory,
   or freed pointers. There may be no readable header before such a pointer;
   the result can be invalid memory access rather than an exception. Header mode
   also cannot reliably diagnose use-after-free or double-free.

``getAllocationRecord`` returns a caller-owned record snapshot if you need the
full record type. The pointer-returning ``findAllocationRecord`` is unsupported
and throws in header mode. Snapshots survive later queries, but do not keep the
allocation alive or update when it is reallocated.

.. note::
   Allocation names, per-allocation backtraces, enumeration of allocation
   records, external allocation registration, and pointer overlap/containment
   queries are unavailable. Per-allocator counters remain available. See
   :doc:`../features/introspection_header` for the complete API restrictions.

.. warning::
   Replay is not supported with introspection headers. Use an allocation-map
   build when you need :doc:`../features/logging_and_replay`.

Performance and Memory Tradeoffs
--------------------------------

Header mode removes allocation-map insertion and removal from the allocation
path and replaces map lookups with direct header reads. Metadata queries need
no global ownership registry, map lock, or separate metadata allocation. This
can reduce overhead when allocations and deallocations are frequent and the
underlying allocator is fast, as with HOST memory or pools. The benefit depends
on allocation sizes, strategy, and workload; it is not a guaranteed speedup.

Each nonzero tracked allocation reserves
``umpire::util::allocation_header_size`` extra bytes, typically 32 bytes on
64-bit platforms. This padding can affect pool size classes, fragmentation,
and cache use, especially for small allocations. The map's metadata storage is
removed, so compare total memory use as well as runtime for your application.

.. warning::
   Prepending the header shifts the user pointer. Pools and
   ``AlignedAllocator`` configured for larger alignments cannot in general
   preserve those alignments for the user pointer. Do not assume that a
   request for 64-byte or 128-byte alignment is preserved in header mode.
   ``FixedPool`` object sizes must also accommodate the header padding.
   Header mode does not improve the alignment supplied by the underlying
   strategy.

.. note::
   Removing the allocation-map lock does not make a pool safe for concurrent
   allocation or deallocation. Continue to use an appropriate strategy such as
   :doc:`thread_safe` when sharing a pool between threads, and synchronize access
   to an allocation's lifetime.

To measure the effect, compare otherwise identical Release builds with header
mode on and off. Enable the benchmark targets and their Google Benchmark
dependency, then build and run:

.. code-block:: console

   cmake -S . -B build-header \
     -DENABLE_BENCHMARKS=ON \
     -DUMPIRE_ENABLE_BENCHMARKS=ON \
     -DENABLE_GBENCHMARK=ON
   cmake --build build-header --target introspection_header_benchmarks
   ./build-header/bin/introspection_header_benchmarks --benchmark_filter=AllocateGetSizeDeallocateHost

Repeat in the allocation-map build. These cases measure the complete
allocate/getSize/deallocate path for HOST allocations. Also measure your
application's allocation pattern, especially if it uses pools or many small
allocations.

Complete Example
----------------

.. literalinclude:: ../../../examples/cookbook/recipe_introspection_header.cpp
   :language: C++
