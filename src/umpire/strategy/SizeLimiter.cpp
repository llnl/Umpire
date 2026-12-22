//////////////////////////////////////////////////////////////////////////////
// Copyright (c) 2016-26, Lawrence Livermore National Security, LLC and Umpire
// project contributors. See the COPYRIGHT file for details.
//
// SPDX-License-Identifier: (MIT)
//////////////////////////////////////////////////////////////////////////////

#include "umpire/strategy/SizeLimiter.hpp"

#include "umpire/ResourceManager.hpp"

namespace umpire {
namespace strategy {

SizeLimiter::SizeLimiter(const std::string& name, int id, Allocator allocator, std::size_t size_limit)
    : AllocationStrategy{name, id, allocator.getAllocationStrategy(), "SizeLimiter"},
      m_allocator(allocator.getAllocationStrategy()),
      m_size_limit(size_limit),
      m_total_size(0)
{
}

void* SizeLimiter::allocate(std::size_t bytes)
{
  // m_total_size never exceeds m_size_limit, so this cannot underflow.
  if (bytes > m_size_limit - m_total_size) {
    UMPIRE_ERROR(out_of_memory_error, "Size limit exceeded.");
  }

  // Only charge the limit once the parent allocation has succeeded.
  void* ret{m_allocator->allocate_internal(bytes)};
  m_total_size += bytes;

  return ret;
}

void SizeLimiter::deallocate(void* ptr, std::size_t size)
{
  m_total_size -= size;
  m_allocator->deallocate_internal(ptr, size);
}

Platform SizeLimiter::getPlatform() noexcept
{
  return m_allocator->getPlatform();
}

MemoryResourceTraits SizeLimiter::getTraits() const noexcept
{
  return m_allocator->getTraits();
}

} // end of namespace strategy
} // end of namespace umpire
