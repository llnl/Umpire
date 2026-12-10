//////////////////////////////////////////////////////////////////////////////
// Copyright (c) 2016-26, Lawrence Livermore National Security, LLC and Umpire
// project contributors. See the COPYRIGHT file for details.
//
// SPDX-License-Identifier: (MIT)
//////////////////////////////////////////////////////////////////////////////
#include <iostream>

#include "umpire/Allocator.hpp"
#include "umpire/ResourceManager.hpp"
#include "umpire/strategy/QuickPool.hpp"

int main(int, char**)
{
  // _sphinx_tag_recipe_header_allocate_start
  auto& rm = umpire::ResourceManager::getInstance();
  auto host = rm.getAllocator("HOST");
  auto pool = rm.makeAllocator<umpire::strategy::QuickPool>("HEADER_RECIPE_POOL", host, 4096, 4096);

  void* data = pool.allocate(1024);
  // _sphinx_tag_recipe_header_allocate_end

  // _sphinx_tag_recipe_header_query_start
  // data is a known live base pointer from a tracked Umpire allocation.
  std::cout << "Allocation size: " << pool.getSize(data) << " bytes\n";
  std::cout << "Owning allocator: " << rm.getAllocator(data).getName() << '\n';

  // This value belongs to the caller; further queries cannot overwrite it.
  const auto metadata = rm.getAllocationMetadata(data);
  std::cout << "Snapshot size: " << metadata.size << " bytes\n";
  // _sphinx_tag_recipe_header_query_end

  // _sphinx_tag_recipe_header_counters_start
  std::cout << "Current size: " << pool.getCurrentSize() << " bytes\n";
  std::cout << "High watermark: " << pool.getHighWatermark() << " bytes\n";
  std::cout << "Allocation count: " << pool.getAllocationCount() << '\n';

  pool.deallocate(data);
  // Do not query data or dereference metadata.ptr after deallocation.
  std::cout << "Allocation count after deallocation: " << pool.getAllocationCount() << '\n';
  // _sphinx_tag_recipe_header_counters_end

  return 0;
}
