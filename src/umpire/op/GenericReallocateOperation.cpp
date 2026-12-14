//////////////////////////////////////////////////////////////////////////////
// Copyright (c) 2016-26, Lawrence Livermore National Security, LLC and Umpire
// project contributors. See the COPYRIGHT file for details.
//
// SPDX-License-Identifier: (MIT)
//////////////////////////////////////////////////////////////////////////////
#include "umpire/op/GenericReallocateOperation.hpp"

#include <cstdlib>

#include "umpire/ResourceManager.hpp"
#include "umpire/config.hpp"
#if defined(UMPIRE_RM_USE_NEW_OPS)
#include "umpire/op.hpp"
#endif
#include "umpire/strategy/AllocationStrategy.hpp"
#include "umpire/util/AllocationRecord.hpp"
#include "umpire/util/Macros.hpp"

// With UMPIRE_RM_USE_NEW_OPS off, this file keeps the legacy behaviour of
// copying via the (now deprecated) ResourceManager::copy methods. Suppress the
// deprecation warning so builds with warnings-as-errors still succeed.
#if !defined(UMPIRE_RM_USE_NEW_OPS)
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
#endif

namespace umpire {
namespace op {

void GenericReallocateOperation::transform(void* current_ptr, void** new_ptr,
                                           util::AllocationRecord* current_allocation,
                                           util::AllocationRecord* new_allocation, std::size_t new_size)
{
  Allocator allocator{new_allocation->strategy};
  *new_ptr = allocator.allocate(new_size);

  const std::size_t old_size = current_allocation->size;
  const std::size_t copy_size = (old_size > new_size) ? new_size : old_size;

#if defined(UMPIRE_RM_USE_NEW_OPS)
  op::op_caller<op::copy>::exec(current_ptr, *new_ptr, copy_size);
#else
  ResourceManager::getInstance().copy(*new_ptr, current_ptr, copy_size);
#endif

  allocator.deallocate(current_ptr);
}

camp::resources::EventProxy<camp::resources::Resource> GenericReallocateOperation::transform_async(
    void* current_ptr, void** new_ptr, util::AllocationRecord* current_allocation,
    util::AllocationRecord* new_allocation, std::size_t new_size, camp::resources::Resource& ctx)
{
  Allocator allocator{new_allocation->strategy};
  *new_ptr = allocator.allocate(new_size);

  const std::size_t old_size = current_allocation->size;
  const std::size_t copy_size = (old_size > new_size) ? new_size : old_size;

#if defined(UMPIRE_RM_USE_NEW_OPS)
  auto event = op::op_caller<op::copy>::exec(current_ptr, *new_ptr, copy_size, ctx);
#else
  auto event = ResourceManager::getInstance().copy(*new_ptr, current_ptr, ctx, copy_size);
#endif

  // NOTE: Intentional blocking point: the copy may still be reading
  // current_ptr, so wait for it to complete before freeing the old buffer.
  static_cast<camp::resources::Event>(event).wait();

  allocator.deallocate(current_ptr);

  return event;
}

} // end of namespace op
} // end of namespace umpire

#if !defined(UMPIRE_RM_USE_NEW_OPS)
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif
#endif
