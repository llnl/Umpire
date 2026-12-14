//////////////////////////////////////////////////////////////////////////////
// Copyright (c) 2016-26, Lawrence Livermore National Security, LLC and Umpire
// project contributors. See the COPYRIGHT file for details.
//
// SPDX-License-Identifier: (MIT)
//////////////////////////////////////////////////////////////////////////////
#include <cstddef>
#include <iostream>

#include "fmt/format.h"
#include "umpire/Allocator.hpp"
#include "umpire/ResourceManager.hpp"
#include "umpire/op.hpp"

int main()
{
  auto& rm = umpire::ResourceManager::getInstance();
  umpire::Allocator alloc = rm.getAllocator("HOST");
  std::cout << fmt::format("Got allocator: {0}", alloc.getName()) << std::endl;

  std::cout << "Available allocators: ";
  for (auto s : rm.getAllocatorNames()) {
    std::cout << s << "  ";
  }
  std::cout << std::endl;

  // Exercise the installed operation headers (include/umpire/op*.hpp).
  constexpr std::size_t len = 16;
  int* src = static_cast<int*>(alloc.allocate(len * sizeof(int)));
  int* dst = static_cast<int*>(alloc.allocate(len * sizeof(int)));

  umpire::memset(src, 0, len);
  for (std::size_t i = 0; i < len; ++i) {
    src[i] = static_cast<int>(i);
  }
  umpire::copy(src, dst, len);

  int status = 0;
  for (std::size_t i = 0; i < len; ++i) {
    if (dst[i] != static_cast<int>(i)) {
      std::cerr << fmt::format("umpire::copy mismatch at {0}", i) << std::endl;
      status = 1;
      break;
    }
  }

  alloc.deallocate(src);
  alloc.deallocate(dst);

  return status;
}
