//////////////////////////////////////////////////////////////////////////////
// Copyright (c) 2016-26, Lawrence Livermore National Security, LLC and Umpire
// project contributors. See the COPYRIGHT file for details.
//
// SPDX-License-Identifier: (MIT)
//////////////////////////////////////////////////////////////////////////////
#ifndef UMPIRE_AllocationMetadata_HPP
#define UMPIRE_AllocationMetadata_HPP

#include <cstddef>

namespace umpire {
namespace strategy {
class AllocationStrategy;
}
namespace util {

/*!
 * \brief A caller-owned snapshot of the metadata needed by memory operations.
 *
 * Later lookups cannot modify this value. It does not extend the lifetime of
 * the allocation or its strategy, and contains no allocation name or backtrace.
 */
struct AllocationMetadata {
  void* ptr;
  std::size_t size;
  strategy::AllocationStrategy* strategy;
};

} // namespace util
} // namespace umpire

#endif // UMPIRE_AllocationMetadata_HPP
