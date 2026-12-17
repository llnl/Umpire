Build and test with rad-bat
===========================

Umpire uses ``rad-bat`` from its pinned RADIUSS Spack Configs submodule for
both local and CI builds. The tool either reuses a maintained host-config
without invoking Spack or runs native Spack to install dependencies and
generate a new host-config. Both paths then invoke Umpire's Python build and
test driver.

Use a host-config
-----------------

Run the complete configure, build, install, test, and installed-example
sequence with an existing host-config:

.. code-block:: bash

  $ scripts/radiuss-spack-configs/bin/rad-bat host-config \
      --host-config host-configs/dane-gcc_13_3_1.cmake \
      --work-dir .rad-bat-work

The project driver also supports ``--build-only`` and ``--test-only`` when
called directly. Developers who want to control individual phases may use the
same host-config with CMake and CTest directly.

Generate a host-config with Spack
---------------------------------

Select one of the stacks provided by RADIUSS Spack Configs and supply the
remaining Umpire variants as the spec:

.. code-block:: bash

  $ export RAD_BAT_STACK=gcc-13.3.1-mvapich2-2.3.7.gcc_13
  $ scripts/radiuss-spack-configs/bin/rad-bat spack \
      --spec "~shared +fortran +tools tests=basic" \
      --work-dir .rad-bat-work \
      --install-tree /path/to/persistent/install \
      --output-dir generated-host-configs

Spack mode records the expanded spec, stack, tool revisions, repositories,
installation, and available CI links in the generated host-config header.

When rad-bat CI jobs provide a stack or spec, they use ``RAD_BAT_STACK`` and
``RAD_BAT_SPEC``. A job may instead define only
``RAD_BAT_HOST_CONFIG_NAME`` when Umpire maintains that host-config
independently.

.. note::

   Rad-bat also accepts the native RSC spellings ``RADIUSS_SPACK_STACK`` and
   ``RADIUSS_SPACK_SPEC`` when developers alternate between rad-bat and direct
   RSC use.

See the RADIUSS Spack Configs ``rad-bat`` documentation for the complete
command and configuration reference. Its legacy Uberenv section remains
available for users of older Umpire releases.
