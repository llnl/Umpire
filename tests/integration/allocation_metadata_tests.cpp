//////////////////////////////////////////////////////////////////////////////
// Copyright (c) 2016-26, Lawrence Livermore National Security, LLC and Umpire
// project contributors. See the COPYRIGHT file for details.
//
// SPDX-License-Identifier: (MIT)
//////////////////////////////////////////////////////////////////////////////
#include <cstdlib>
#include <cstring>
#include <string>

#include "gtest/gtest.h"
#include "umpire/ResourceManager.hpp"
#include "umpire/util/AllocationMetadata.hpp"

#if !defined(_WIN32)
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace {
// A strategy may legitimately inspect other allocations while allocating.
// Repeated queries used to overwrite the record held by reallocate/move.
class QueryingStrategy : public umpire::strategy::AllocationStrategy {
 public:
  QueryingStrategy(const std::string& name, int id, umpire::Allocator parent, void* sample)
      : AllocationStrategy(name, id, parent.getAllocationStrategy(), "QueryingStrategy"), m_sample{sample}
  {
  }

  void* allocate(std::size_t bytes) override
  {
    for (int i = 0; i < 16; ++i) {
      umpire::ResourceManager::getInstance().getSize(m_sample);
    }
    void* ptr = std::malloc(bytes);
    if (!ptr) {
      throw std::bad_alloc{};
    }
    std::memset(ptr, 85, bytes);
    return ptr;
  }

  void deallocate(void* ptr, std::size_t) override { std::free(ptr); }
  umpire::Platform getPlatform() noexcept override { return umpire::Platform::host; }

 private:
  void* m_sample;
};
} // namespace

TEST(AllocationMetadata, SnapshotsSurviveOtherLookups)
{
  auto& rm = umpire::ResourceManager::getInstance();
  auto host = rm.getAllocator("HOST");
  const std::string name(64, 's');
  void* ptr = host.allocate(name, 64);
  void* other = host.allocate(16);
  const auto metadata = rm.getAllocationMetadata(ptr);
  const auto record = rm.getAllocationRecord(ptr);

  for (int i = 0; i < 100; ++i) {
    EXPECT_EQ(16, rm.getSize(other));
    EXPECT_EQ(other, rm.getAllocationRecord(other).ptr);
  }
  EXPECT_EQ(ptr, metadata.ptr);
  EXPECT_EQ(64, metadata.size);
  EXPECT_EQ(host.getAllocationStrategy(), metadata.strategy);
  EXPECT_EQ(ptr, record.ptr);
  EXPECT_EQ(64, record.size);
  EXPECT_EQ(host.getAllocationStrategy(), record.strategy);
#if defined(UMPIRE_ENABLE_INTROSPECTION_HEADER)
  EXPECT_TRUE(record.name.empty());
  EXPECT_THROW(rm.findAllocationRecord(ptr), umpire::runtime_error);
#else
  EXPECT_EQ(name, record.name);
  EXPECT_EQ(name, rm.findAllocationRecord(ptr)->name);
#endif
  host.deallocate(other);
  host.deallocate(ptr);
}

TEST(AllocationMetadata, NestedQueriesPreserveReallocatedData)
{
  auto& rm = umpire::ResourceManager::getInstance();
  auto host = rm.getAllocator("HOST");
  void* sample = host.allocate(16);
  auto allocator = rm.makeAllocator<QueryingStrategy>("metadata_reallocate", host, sample);
  camp::resources::Resource resource{camp::resources::Host{}};

  for (bool async : {false, true}) {
    void* ptr = allocator.allocate(64);
    std::memset(ptr, 42, 64);
    for (std::size_t size : {128, 32}) {
      ptr = async ? rm.reallocate(ptr, size, allocator, resource) : rm.reallocate(ptr, size, allocator);
      EXPECT_EQ(size, rm.getSize(ptr));
      const auto bytes = size < 64 ? size : 64;
      for (std::size_t i = 0; i < bytes; ++i) {
        EXPECT_EQ(42, static_cast<unsigned char*>(ptr)[i]) << "byte " << i;
      }
      EXPECT_EQ(allocator.getId(), rm.getAllocator(ptr).getId());
      EXPECT_EQ(1, allocator.getAllocationCount());
    }
    allocator.deallocate(ptr);
    EXPECT_EQ(0, allocator.getAllocationCount());
    EXPECT_EQ(0, allocator.getCurrentSize());
  }
  rm.destroyAllocator(allocator.getId());
  host.deallocate(sample);
}

TEST(AllocationMetadata, NestedQueriesPreserveMovedData)
{
  auto& rm = umpire::ResourceManager::getInstance();
  auto host = rm.getAllocator("HOST");
  void* sample = host.allocate(16);
  auto allocator = rm.makeAllocator<QueryingStrategy>("metadata_move", host, sample);
  void* ptr = host.allocate(64);
  std::memset(ptr, 42, 64);
  auto moved = static_cast<unsigned char*>(rm.move(ptr, allocator));
  for (std::size_t i = 0; i < 64; ++i) {
    EXPECT_EQ(42, moved[i]) << "byte " << i;
  }
  EXPECT_EQ(allocator.getId(), rm.getAllocator(moved).getId());
  allocator.deallocate(moved);
  rm.destroyAllocator(allocator.getId());
  host.deallocate(sample);
}

TEST(AllocationMetadata, OwnershipProbingContract)
{
  auto& rm = umpire::ResourceManager::getInstance();
  auto host = rm.getAllocator("HOST");
  void* ptr = host.allocate(64);
  int stack_value = 0;
  void* external = std::malloc(64);
  ASSERT_NE(nullptr, external);
  EXPECT_FALSE(rm.hasAllocator(nullptr));
#if defined(UMPIRE_ENABLE_INTROSPECTION_HEADER)
  for (void* candidate : {ptr, external, static_cast<void*>(&stack_value)}) {
    EXPECT_THROW(rm.hasAllocator(candidate), umpire::runtime_error);
  }
#else
  EXPECT_TRUE(rm.hasAllocator(ptr));
  EXPECT_FALSE(rm.hasAllocator(external));
  EXPECT_FALSE(rm.hasAllocator(&stack_value));
#endif
  std::free(external);
  host.deallocate(ptr);
}

#if !defined(_WIN32)
TEST(AllocationMetadata, OwnershipProbeDoesNotReadBeforePointer)
{
  const auto page = static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
  void* mapping = mmap(nullptr, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  ASSERT_NE(MAP_FAILED, mapping);
  ASSERT_EQ(0, mprotect(mapping, page, PROT_NONE));
  void* ptr = static_cast<char*>(mapping) + page;
  auto& rm = umpire::ResourceManager::getInstance();
#if defined(UMPIRE_ENABLE_INTROSPECTION_HEADER)
  EXPECT_THROW(rm.hasAllocator(ptr), umpire::runtime_error);
#else
  EXPECT_FALSE(rm.hasAllocator(ptr));
#endif
  EXPECT_EQ(0, munmap(mapping, 2 * page));
}
#endif
