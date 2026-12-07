//////////////////////////////////////////////////////////////////////////////
// Copyright (c) 2016-26, Lawrence Livermore National Security, LLC and Umpire
// project contributors. See the COPYRIGHT file for details.
//
// SPDX-License-Identifier: (MIT)
//////////////////////////////////////////////////////////////////////////////
#include "umpire/ResourceManager.hpp"
#include "umpire/strategy/DynamicPoolList.hpp"
#include "umpire/strategy/FixedPool.hpp"
#include "umpire/util/AllocationHeader.hpp"

static auto& rm = umpire::ResourceManager::getInstance();

static auto alloc = rm.getAllocator("HOST");
static auto dyn_pool_alloc = rm.makeAllocator<umpire::strategy::DynamicPoolList>("host_dyn_pool", alloc);
#if defined(UMPIRE_ENABLE_INTROSPECTION_HEADER)
static constexpr std::size_t fixed_object_size = 512 + umpire::util::allocation_header_size;
#else
static constexpr std::size_t fixed_object_size = 512;
#endif
static auto fixed_pool_alloc =
    rm.makeAllocator<umpire::strategy::FixedPool>("host_fixed_pool", alloc, fixed_object_size);

static void* alloc_data{alloc.allocate(512)};
static void* dyn_pool_data{dyn_pool_alloc.allocate(512)};
static void* fixed_pool_data{fixed_pool_alloc.allocate(512)};

int main()
{
  alloc.deallocate(alloc_data);
  dyn_pool_alloc.deallocate(dyn_pool_data);
  fixed_pool_alloc.deallocate(fixed_pool_data);
  return 0;
}
