//////////////////////////////////////////////////////////////////////////////
// Copyright (c) 2016-26, Lawrence Livermore National Security, LLC and Umpire
// project contributors. See the COPYRIGHT file for details.
//
// SPDX-License-Identifier: (MIT)
//////////////////////////////////////////////////////////////////////////////
#include "umpire/config.hpp"
#include "umpire/util/AllocationHeader.hpp"

// Test-only bridge: keep Fortran expectations tied to the platform's header
// layout without exposing implementation constants in the public bindings.
extern "C" std::size_t umpire_test_header_size()
{
#if defined(UMPIRE_ENABLE_INTROSPECTION_HEADER)
  return umpire::util::allocation_header_size;
#else
  return 0;
#endif
}

extern "C" std::size_t umpire_test_header_alignment()
{
  return umpire::util::allocation_header_alignment;
}
