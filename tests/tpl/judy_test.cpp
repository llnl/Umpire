//////////////////////////////////////////////////////////////////////////////
// Copyright (c) 2016-26, Lawrence Livermore National Security, LLC and Umpire
// project contributors. See the COPYRIGHT file for details.
//
// SPDX-License-Identifier: (MIT)
//////////////////////////////////////////////////////////////////////////////

#include "umpire/judy/judy.h"

#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "gtest/gtest.h"

class JudyTest : public ::testing::Test {
 protected:
  //  judy_open:  open a new judy array returning a judy object.
  JudyTest() : array{judy_open(key_length, key_depth)}
  {
  }

  ~JudyTest()
  {
    judy_close(array);
  }

  void TearDown() override
  {
  }

  const unsigned int key_depth{1};
  const unsigned int key_length{sizeof(uintptr_t)};
  const uint64_t bad_judy_base{0x0000200000070000};
  const uint64_t max_keys{1000};
  Judy* array;
};

TEST_F(JudyTest, Construction)
{
  EXPECT_TRUE(array != nullptr);
}

TEST_F(JudyTest, WriteValues)
{
  EXPECT_TRUE(array != nullptr);

  for (uint64_t key = bad_judy_base; key < bad_judy_base + max_keys; key++) {
    uint64_t k{key};

    // judy_cell:  insert a string into the judy array, return cell pointer.
    JudySlot* cell{judy_cell(array, reinterpret_cast<unsigned char*>(&k), key_length)};
    EXPECT_TRUE(cell != nullptr);

    uint64_t* val{reinterpret_cast<uint64_t*>(cell)};
    *val = key + 1; // Just make up a non-zero value, doesn't matter what
  }

  for (uint64_t key = bad_judy_base; key < bad_judy_base + max_keys; key++) {
    {
      uint64_t k{key};

      // judy_strt: retrieve the cell pointer greater than or equal to given key
      JudySlot* cell{judy_strt(array, reinterpret_cast<unsigned char*>(&k), key_length)};
      EXPECT_TRUE(cell != nullptr);

      uint64_t* val{reinterpret_cast<uint64_t*>(cell)};

      EXPECT_EQ(*val, key + 1);

      k = 0;
      judy_key(array, reinterpret_cast<unsigned char*>(&k), key_length);

      EXPECT_EQ(k, key);
    }

    {
      uint64_t k{key};

      // judy_slot: retrieve the cell pointer, or return NULL for a given key.
      JudySlot* cell{judy_slot(array, reinterpret_cast<unsigned char*>(&k), key_length)};
      EXPECT_TRUE(cell != nullptr);

      // judy_key:   retrieve the string value for the most recent judy query.
      uint64_t* val{reinterpret_cast<uint64_t*>(cell)};

      EXPECT_EQ(*val, key + 1);

      k = 0;
      judy_key(array, reinterpret_cast<unsigned char*>(&k), key_length);
      EXPECT_EQ(k, key);
    }
  }
}

class JudyPackedKeyTest : public JudyTest, public ::testing::WithParamInterface<unsigned int> {
};

TEST_P(JudyPackedKeyTest, LookupAndReconstruct)
{
  const unsigned int keysize = GetParam();
  std::vector<judyvalue> keys;
  judyvalue prefix = 0;
  for (unsigned int byte = keysize; byte + 1 < JUDY_key_size; ++byte) {
    prefix = (prefix << 8) | 0xa5;
  }

  // Four groups force the common prefix into radix nodes, leaving keysize
  // bytes packed in each group's leaf. Full-width keys fit in the root.
  const unsigned int groups = keysize == JUDY_key_size ? 1 : 4;
  for (unsigned int group = 1; group <= groups; ++group) {
    for (unsigned int i = 0; i < 16; ++i) {
      judyvalue key = keysize == JUDY_key_size ? 0 : (prefix << 8) | group;
      for (unsigned int byte = keysize; byte > 0; --byte) {
        key = (key << 8) | (byte == 1 ? 2 * (i + 1) : 0x50 + byte);
      }
      keys.push_back(key);
    }
  }

  for (auto it = keys.rbegin(); it != keys.rend(); ++it) {
    JudySlot* cell = judy_cell(array, reinterpret_cast<const unsigned char*>(&*it), key_length);
    ASSERT_NE(cell, nullptr);
    *cell = *it + 1;
  }

  for (judyvalue key : keys) {
    JudySlot* cell = judy_slot(array, reinterpret_cast<const unsigned char*>(&key), key_length);
    ASSERT_NE(cell, nullptr);
    EXPECT_EQ(*cell, key + 1);

    judyvalue found = 0;
    EXPECT_EQ(judy_key(array, reinterpret_cast<unsigned char*>(&found), key_length), key_length);
    EXPECT_EQ(found, key);

    // Inserting an existing key must return its original value cell.
    EXPECT_EQ(judy_cell(array, reinterpret_cast<const unsigned char*>(&key), key_length), cell);
    EXPECT_EQ(*cell, key + 1);

    judyvalue missing = key + 1;
    EXPECT_EQ(judy_slot(array, reinterpret_cast<const unsigned char*>(&missing), key_length), nullptr);
  }
}

INSTANTIATE_TEST_SUITE_P(KeyWidths, JudyPackedKeyTest, ::testing::Range(1u, JUDY_key_size + 1u));

class JudyRadixLeafTest : public JudyTest {
 protected:
  void SetUp() override
  {
    // Enough odd keys force a radix leaf and leave inner slot zero empty.
    for (unsigned int i = 0; i < count; ++i) {
      judyvalue key = first_key + 2 * i;
      JudySlot* cell = judy_cell(array, reinterpret_cast<const unsigned char*>(&key), key_length);
      ASSERT_NE(cell, nullptr);
      *cell = key + 1;
    }
  }

  const judyvalue first_key{0x10001};
  const unsigned int count{128};
};

TEST_F(JudyRadixLeafTest, LastReturnsSelectedCell)
{
  const judyvalue last_key = first_key + 2 * (count - 1);
  JudySlot* cell = judy_end(array);
  ASSERT_NE(cell, nullptr);
  EXPECT_EQ(*cell, last_key + 1);

  judyvalue found = 0;
  EXPECT_EQ(judy_key(array, reinterpret_cast<unsigned char*>(&found), key_length), key_length);
  EXPECT_EQ(found, last_key);
}

TEST_F(JudyRadixLeafTest, PreviousReturnsSelectedCell)
{
  judyvalue last_key = first_key + 2 * (count - 1);
  ASSERT_NE(judy_slot(array, reinterpret_cast<const unsigned char*>(&last_key), key_length), nullptr);

  for (unsigned int i = count - 1; i > 0; --i) {
    const judyvalue expected = first_key + 2 * (i - 1);
    JudySlot* cell = judy_prv(array);
    ASSERT_NE(cell, nullptr);
    EXPECT_EQ(*cell, expected + 1);

    judyvalue found = 0;
    EXPECT_EQ(judy_key(array, reinterpret_cast<unsigned char*>(&found), key_length), key_length);
    EXPECT_EQ(found, expected);
  }
  EXPECT_EQ(judy_prv(array), nullptr);
}

TEST(JudyStringTest, PackedKeys)
{
  std::unique_ptr<Judy, decltype(&judy_close)> array{judy_open(32, 0), judy_close};
  ASSERT_NE(array, nullptr);
  std::vector<std::string> keys;
  for (unsigned int i = 0; i < 64; ++i) {
    keys.push_back(std::string("shared-prefix-") + static_cast<char>('a' + i / 16) + static_cast<char>('a' + i % 16));
  }

  for (auto it = keys.rbegin(); it != keys.rend(); ++it) {
    JudySlot* cell = judy_cell(array.get(), reinterpret_cast<const unsigned char*>(it->c_str()), it->size());
    ASSERT_NE(cell, nullptr);
    *cell = it->back();
  }

  for (const auto& key : keys) {
    JudySlot* cell = judy_slot(array.get(), reinterpret_cast<const unsigned char*>(key.c_str()), key.size());
    ASSERT_NE(cell, nullptr);
    EXPECT_EQ(*cell, key.back());

    unsigned char found[32] = {};
    EXPECT_EQ(judy_key(array.get(), found, sizeof(found)), key.size());
    EXPECT_EQ(std::string(reinterpret_cast<const char*>(found)), key);
  }
}
