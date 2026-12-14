/*
  Two Level Segregated Fit memory allocator.

  C++ port of Odin's `core:mem/tlsf` (Jeroen van Rijn), which is itself a port of
  Matt Conte's C implementation. Made available under tlsf's LICENSE (BSD 3-clause):

  Copyright (c) 2006-2016, Matthew Conte
  All rights reserved.

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions are met:
      * Redistributions of source code must retain the above copyright
        notice, this list of conditions and the following disclaimer.
      * Redistributions in binary form must reproduce the above copyright
        notice, this list of conditions and the following disclaimer in the
        documentation and/or other materials provided with the distribution.
      * Neither the name of the copyright holder nor the
        names of its contributors may be used to endorse or promote products
        derived from this software without specific prior written permission.

  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
  ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
  WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
  DISCLAIMED. IN NO EVENT SHALL MATTHEW CONTE BE LIABLE FOR ANY
  DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
  (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
  LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
  ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
  (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
  SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

  Altered source version: translated from Odin to C++ for `sl`.

  O(1) allocate/free/resize. Free blocks are binned by size into a two-level
  table (power-of-two first level, SL_INDEX_COUNT linear subdivisions per level)
  with bitmaps, so finding a fit is two find-first-set operations.

  Usage:
    TlsfAllocator tlsf(4 * MB);                    // owns a 4MB pool from heap_alloc
    TlsfAllocator grow(1 * MB, 1 * MB);            // grows by >= 1MB pools when full
    TlsfAllocator fixed(my_buf, sizeof(my_buf));   // uses your buffer, never grows
*/

#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "heap_allocator.hpp"  // default backing allocator

#ifndef TLSF_SL_INDEX_COUNT_LOG2
// log2 of number of linear subdivisions of block sizes. 4 or 5 are typical.
#define TLSF_SL_INDEX_COUNT_LOG2 5
#endif

class TlsfAllocator final : public MemoryAllocator {
public:
  // ---- tuning constants (same values as the Odin/C versions) ----
  static constexpr size_t SL_INDEX_COUNT_LOG2 = TLSF_SL_INDEX_COUNT_LOG2;
  static constexpr size_t ALIGN_SIZE_LOG2 = sizeof(void*) == 8 ? 3 : 2;
  static constexpr size_t ALIGN_SIZE = size_t{1} << ALIGN_SIZE_LOG2;
  static constexpr size_t FL_INDEX_MAX = sizeof(void*) == 8 ? 32 : 30;
  static constexpr size_t SL_INDEX_COUNT = size_t{1} << SL_INDEX_COUNT_LOG2;
  static constexpr size_t FL_INDEX_SHIFT = SL_INDEX_COUNT_LOG2 + ALIGN_SIZE_LOG2;
  static constexpr size_t FL_INDEX_COUNT = FL_INDEX_MAX - FL_INDEX_SHIFT + 1;
  static constexpr size_t SMALL_BLOCK_SIZE = size_t{1} << FL_INDEX_SHIFT;

  static_assert(FL_INDEX_MAX < 36);
  static_assert(sizeof(uint32_t) * 8 >= SL_INDEX_COUNT, "sl_bitmap is u32");
  static_assert(ALIGN_SIZE == SMALL_BLOCK_SIZE / SL_INDEX_COUNT);

private:
  /*
    Block header. Subtleties (from the original):
    - `prev_phys_block` is only valid if the previous block is free, and it is
      physically stored in the last word of the previous block.
    - `next_free` / `prev_free` are only valid if the block is free; for a used
      block that space is user data.
    - The two low bits of `size` are flags (sizes are always multiples of 4).
  */
  struct BlockHeader {
    BlockHeader* prev_phys_block;
    size_t size;  // excluding the block header
    BlockHeader* next_free;
    BlockHeader* prev_free;
  };

  // Pools are tracked so they can be freed and re-added on freeAll().
  // The first pool's record lives in the allocator; grown pools store their
  // record at the start of their own buffer.
  struct Pool {
    unsigned char* data = nullptr;  // usable region handed to pool_add
    size_t len = 0;
    void* raw = nullptr;  // what to give back to the backing allocator (nullptr = not owned)
    Pool* next = nullptr;
  };

  static constexpr size_t BLOCK_HEADER_FREE = size_t{1} << 0;
  static constexpr size_t BLOCK_HEADER_PREV_FREE = size_t{1} << 1;
  static constexpr size_t BLOCK_HEADER_OVERHEAD = sizeof(size_t);
  static constexpr size_t POOL_OVERHEAD = 2 * BLOCK_HEADER_OVERHEAD;
  static constexpr size_t BLOCK_START_OFFSET = offsetof(BlockHeader, size) + sizeof(size_t);
  static constexpr size_t BLOCK_SIZE_MIN = sizeof(BlockHeader) - sizeof(BlockHeader*);
  static constexpr size_t BLOCK_SIZE_MAX = size_t{1} << FL_INDEX_MAX;
  static constexpr size_t GAP_MINIMUM = sizeof(BlockHeader);
  static constexpr size_t POOL_RECORD_SIZE =
      alignForwardSize(sizeof(Pool), alignof(std::max_align_t));

  static_assert(offsetof(BlockHeader, prev_phys_block) == 0);

  // Empty lists point at this block to indicate they are free.
  BlockHeader m_block_null{};
  uint32_t m_fl_bitmap = 0;
  uint32_t m_sl_bitmap[FL_INDEX_COUNT]{};
  BlockHeader* m_blocks[FL_INDEX_COUNT][SL_INDEX_COUNT]{};

  Pool m_pool{};
  MemoryAllocator* m_backing = nullptr;
  size_t m_grow_size = 0;  // 0 = never grow

public:
  // If true (default) allocate() and resize()-growth zero memory, like the
  // Arena/Stack/Pool allocators. Set false for raw speed.
  bool zero_memory = true;

  // Owning: grabs `pool_size` usable bytes from `backing`. If grow_size > 0,
  // adds pools of at least grow_size bytes from `backing` when out of memory.
  explicit TlsfAllocator(size_t pool_size = MB, size_t grow_size = 0,
                         MemoryAllocator& backing = heap_alloc) noexcept
      : m_backing{&backing},
        m_grow_size{grow_size} {
    const size_t raw_len = alignForwardSize(pool_size + POOL_OVERHEAD, ALIGN_SIZE);
    void* raw = backing.allocate(raw_len, alignof(std::max_align_t));
    if (!raw) panic("TlsfAllocator: backing allocator failed");
    m_pool.data = static_cast<unsigned char*>(raw);
    m_pool.len = raw_len;
    m_pool.raw = raw;
    if (!m_checkPoolSize(raw_len)) panic("TlsfAllocator: invalid pool size");
    freeAll();
  }

  // Non-owning, non-growing: manage a caller-provided buffer (must be 8-aligned).
  TlsfAllocator(void* buf, size_t len) noexcept {
    if (reinterpret_cast<uintptr_t>(buf) % ALIGN_SIZE != 0)
      panic("TlsfAllocator: unaligned buffer");
    if (!m_checkPoolSize(len)) panic("TlsfAllocator: buffer too small or too large");
    m_pool.data = static_cast<unsigned char*>(buf);
    m_pool.len = len;
    freeAll();
  }

  ~TlsfAllocator() noexcept {
    for (Pool* p = m_pool.next; p != nullptr;) {
      Pool* next = p->next;
      if (m_backing->canAlwaysFree()) m_backing->free(p->raw);
      p = next;
    }
    if (m_pool.raw && m_backing->canAlwaysFree()) m_backing->free(m_pool.raw);
  }

  TlsfAllocator(const TlsfAllocator&) = delete;
  TlsfAllocator& operator=(const TlsfAllocator&) = delete;
  // Not movable: free lists point at m_block_null inside this object.
  TlsfAllocator(TlsfAllocator&&) = delete;
  TlsfAllocator& operator=(TlsfAllocator&&) = delete;

  // ---------------- MemoryAllocator interface ----------------

  void* allocate(size_t size, size_t align = DEFAULT_ALIGNMENT) noexcept override {
    if (align == 0) align = 1;
    if (!isPowerOfTwo(align)) panic("TlsfAllocator: alignment must be a power of two");
    if (size == 0) return nullptr;

    void* p = m_allocNonZeroed(size, align);
    if (p && zero_memory) std::memset(p, 0, size);
    return p;
  }

  void free(void* ptr) noexcept override {
    if (!ptr) return;
    BlockHeader* block = m_blockFromPtr(ptr);
    if (m_isFree(block)) panic("TlsfAllocator: double free");
    m_markAsFree(block);
    block = m_mergePrev(block);
    block = m_mergeNext(block);
    m_blockInsert(block);
  }

  void* resize(void* ptr, size_t old_size, size_t new_size,
               size_t alignment = DEFAULT_ALIGNMENT) noexcept override {
    if (alignment == 0) alignment = 1;
    if (ptr && new_size == 0) {
      free(ptr);
      return nullptr;
    }
    if (!ptr) return allocate(new_size, alignment);

    BlockHeader* block = m_blockFromPtr(ptr);
    if (m_isFree(block)) panic("TlsfAllocator: resize of freed block");
    BlockHeader* next = m_next(block);

    const size_t curr_size = m_size(block);
    const size_t combined = curr_size + m_size(next) + BLOCK_HEADER_OVERHEAD;
    const size_t adjust = m_adjustRequestSize(new_size, ALIGN_SIZE);
    if (adjust == 0) return nullptr;  // too large (original would underflow in trim)

    // How many bytes are actually valid user data.
    size_t min_size = curr_size < new_size ? curr_size : new_size;
    if (old_size != 0 && old_size < min_size) min_size = old_size;

    // A stricter alignment than the block has cannot be met in place.
    const bool misaligned = reinterpret_cast<uintptr_t>(ptr) % alignment != 0;
    if (misaligned || (adjust > curr_size && (!m_isFree(next) || adjust > combined))) {
      void* res = m_allocNonZeroed(new_size, alignment);
      if (!res) return nullptr;
      std::memcpy(res, ptr, min_size);
      if (zero_memory && new_size > min_size) {
        std::memset(static_cast<unsigned char*>(res) + min_size, 0, new_size - min_size);
      }
      free(ptr);
      return res;
    }

    if (adjust > curr_size) {
      (void)m_mergeNext(block);
      m_markAsUsed(block);
    }

    m_trimUsed(block, adjust);
    if (zero_memory && new_size > min_size) {
      std::memset(static_cast<unsigned char*>(ptr) + min_size, 0, new_size - min_size);
    }
    return ptr;
  }

  bool canResize() const noexcept override {
    return true;
  }
  bool canAlwaysFree() const noexcept override {
    return true;
  }
  size_t getChunkSize() const noexcept override {
    if (m_grow_size > 0) return BLOCK_SIZE_MAX - POOL_OVERHEAD - POOL_RECORD_SIZE - 64;
    size_t largest = 0;
    for (const Pool* p = &m_pool; p; p = p->next) {
      size_t b = m_alignDown(p->len - POOL_OVERHEAD, ALIGN_SIZE);
      if (b > largest) largest = b;
    }
    return largest;
  }
  AllocType getType() const noexcept override {
    return AllocType::Tlsf;
  }

  // ---------------- extras ----------------

  // Release every allocation at once. Grown pools are kept (and reused).
  void freeAll() noexcept {
    m_block_null.next_free = &m_block_null;
    m_block_null.prev_free = &m_block_null;
    m_fl_bitmap = 0;
    for (size_t i = 0; i < FL_INDEX_COUNT; ++i) {
      m_sl_bitmap[i] = 0;
      for (size_t j = 0; j < SL_INDEX_COUNT; ++j) m_blocks[i][j] = &m_block_null;
    }
    for (Pool* p = &m_pool; p != nullptr; p = p->next) m_poolAdd(p->data, p->len);
  }

  template <typename T>
  T* alloc(size_t count = 1) noexcept {
    if (count > SIZE_MAX / sizeof(T)) return nullptr;
    return static_cast<T*>(allocate(sizeof(T) * count, alignof(T)));
  }

  template <typename T, typename... Args>
  T* create(Args&&... args) noexcept {
    void* mem = allocate(sizeof(T), alignof(T));
    return mem ? ::new (mem) T(static_cast<Args&&>(args)...) : nullptr;
  }

  template <typename T>
  void destroy(T* ptr) noexcept {
    if (!ptr) return;
    ptr->~T();
    free(ptr);
  }

  // Usable size of an allocation (>= what was requested).
  size_t usableSize(const void* ptr) const noexcept {
    return ptr ? m_size(m_blockFromPtr(const_cast<void*>(ptr))) : 0;
  }

  // Estimate a pool size for `count` allocations of `size` with `alignment`.
  static constexpr size_t estimatePoolSize(size_t count, size_t size,
                                           size_t alignment = DEFAULT_ALIGNMENT) noexcept {
    const size_t per = alignForwardSize(size + alignment + BLOCK_HEADER_OVERHEAD, ALIGN_SIZE);
    return count * per + POOL_OVERHEAD;
  }

  struct Stats {
    size_t pools = 0;
    size_t used_blocks = 0, used_bytes = 0;
    size_t free_blocks = 0, free_bytes = 0;
    size_t largest_free = 0;
  };

  // Walks every pool. O(n); for debugging/telemetry, not hot paths.
  Stats stats() const noexcept {
    Stats s{};
    for (const Pool* p = &m_pool; p; p = p->next) {
      ++s.pools;
      for (BlockHeader* b = m_firstBlock(p); !m_isLast(b); b = m_next(b)) {
        if (m_isFree(b)) {
          ++s.free_blocks;
          s.free_bytes += m_size(b);
          if (m_size(b) > s.largest_free) s.largest_free = m_size(b);
        } else {
          ++s.used_blocks;
          s.used_bytes += m_size(b);
        }
      }
    }
    return s;
  }

  // Verifies all internal invariants (physical chain, flags, free lists,
  // bitmaps). Returns false and prints the first problem found.
  bool checkIntegrity() const noexcept {
    auto fail = [](const char* m) {
      std::fprintf(stderr, "TLSF integrity: %s\n", m);
      return false;
    };
    size_t free_phys = 0;
    for (const Pool* p = &m_pool; p; p = p->next) {
      bool prev_free = false;
      BlockHeader* prev = nullptr;
      for (BlockHeader* b = m_firstBlock(p);; b = m_next(b)) {
        if (m_isPrevFree(b) != prev_free) return fail("prev_free flag mismatch");
        if (prev_free && b->prev_phys_block != prev) return fail("bad prev_phys_block");
        if (m_isLast(b)) break;
        if (m_isFree(b)) {
          if (prev_free) return fail("two adjacent free blocks (missed coalesce)");
          ++free_phys;
        }
        if (m_size(b) < BLOCK_SIZE_MIN) return fail("block below minimum size");
        prev_free = m_isFree(b);
        prev = b;
      }
    }
    size_t free_listed = 0;
    for (size_t i = 0; i < FL_INDEX_COUNT; ++i) {
      const bool fl_bit = (m_fl_bitmap >> i) & 1u;
      if (fl_bit != (m_sl_bitmap[i] != 0)) return fail("fl/sl bitmap mismatch");
      for (size_t j = 0; j < SL_INDEX_COUNT; ++j) {
        const bool sl_bit = (m_sl_bitmap[i] >> j) & 1u;
        BlockHeader* b = m_blocks[i][j];
        if (sl_bit != (b != &m_block_null)) return fail("sl bitmap / list mismatch");
        for (; b != &m_block_null; b = b->next_free) {
          if (!m_isFree(b)) return fail("used block in free list");
          auto [fl, sl] = m_mappingInsert(m_size(b));
          if (static_cast<size_t>(fl) != i || static_cast<size_t>(sl) != j)
            return fail("block in wrong bin");
          ++free_listed;
        }
      }
    }
    if (free_listed != free_phys) return fail("free list count != physical free blocks");
    return true;
  }

private:
  // ---------------- bit helpers ----------------
  static int32_t m_ffs(uint32_t w) noexcept {
    return w == 0 ? -1 : static_cast<int32_t>(std::countr_zero(w));
  }
  static int32_t m_flsSize(size_t s) noexcept {
    return static_cast<int32_t>(sizeof(size_t) * 8 - 1) - static_cast<int32_t>(std::countl_zero(s));
  }

  static size_t m_alignUp(size_t x, size_t a) noexcept {
    return (x + (a - 1)) & ~(a - 1);
  }
  static size_t m_alignDown(size_t x, size_t a) noexcept {
    return x - (x & (a - 1));
  }
  static void* m_alignPtr(void* p, size_t a) noexcept {
    return reinterpret_cast<void*>(alignForwardUintptr(reinterpret_cast<uintptr_t>(p), a));
  }

  static bool m_checkPoolSize(size_t len) noexcept {
    if (len <= POOL_OVERHEAD) return false;
    const size_t bytes = m_alignDown(len - POOL_OVERHEAD, ALIGN_SIZE);
    return bytes >= BLOCK_SIZE_MIN && bytes <= BLOCK_SIZE_MAX;
  }

  // ---------------- block accessors ----------------
  static size_t m_size(const BlockHeader* b) noexcept {
    return b->size & ~(BLOCK_HEADER_FREE | BLOCK_HEADER_PREV_FREE);
  }
  static void m_setSize(BlockHeader* b, size_t size) noexcept {
    b->size = size | (b->size & (BLOCK_HEADER_FREE | BLOCK_HEADER_PREV_FREE));
  }
  static bool m_isLast(const BlockHeader* b) noexcept {
    return m_size(b) == 0;
  }
  static bool m_isFree(const BlockHeader* b) noexcept {
    return (b->size & BLOCK_HEADER_FREE) != 0;
  }
  static void m_setFree(BlockHeader* b) noexcept {
    b->size |= BLOCK_HEADER_FREE;
  }
  static void m_setUsed(BlockHeader* b) noexcept {
    b->size &= ~BLOCK_HEADER_FREE;
  }
  static bool m_isPrevFree(const BlockHeader* b) noexcept {
    return (b->size & BLOCK_HEADER_PREV_FREE) != 0;
  }
  static void m_setPrevFree(BlockHeader* b) noexcept {
    b->size |= BLOCK_HEADER_PREV_FREE;
  }
  static void m_setPrevUsed(BlockHeader* b) noexcept {
    b->size &= ~BLOCK_HEADER_PREV_FREE;
  }

  static BlockHeader* m_blockFromPtr(void* p) noexcept {
    return reinterpret_cast<BlockHeader*>(reinterpret_cast<uintptr_t>(p) - BLOCK_START_OFFSET);
  }
  static void* m_blockToPtr(BlockHeader* b) noexcept {
    return reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(b) + BLOCK_START_OFFSET);
  }
  static BlockHeader* m_offsetToBlock(void* p, size_t size) noexcept {
    return reinterpret_cast<BlockHeader*>(reinterpret_cast<uintptr_t>(p) + size);
  }
  static BlockHeader* m_offsetToBlockBackwards(void* p, size_t size) noexcept {
    return reinterpret_cast<BlockHeader*>(reinterpret_cast<uintptr_t>(p) - size);
  }
  static BlockHeader* m_firstBlock(const Pool* p) noexcept {
    return m_offsetToBlockBackwards(p->data, BLOCK_HEADER_OVERHEAD);
  }

  static BlockHeader* m_prev(BlockHeader* b) noexcept {
    return b->prev_phys_block;
  }
  static BlockHeader* m_next(BlockHeader* b) noexcept {
    return m_offsetToBlock(m_blockToPtr(b), m_size(b) - BLOCK_HEADER_OVERHEAD);
  }
  // Link a block with its physical neighbor, return the neighbor.
  static BlockHeader* m_linkNext(BlockHeader* b) noexcept {
    BlockHeader* next = m_next(b);
    next->prev_phys_block = b;
    return next;
  }
  static void m_markAsFree(BlockHeader* b) noexcept {
    BlockHeader* next = m_linkNext(b);
    m_setPrevFree(next);
    m_setFree(b);
  }
  static void m_markAsUsed(BlockHeader* b) noexcept {
    BlockHeader* next = m_next(b);
    m_setPrevUsed(next);
    m_setUsed(b);
  }

  // Align size to `align`, clamp to the internal minimum. 0 = too large.
  static size_t m_adjustRequestSize(size_t size, size_t align) noexcept {
    if (size == 0 || size > BLOCK_SIZE_MAX) return 0;
    const size_t aligned = m_alignUp(size, align);
    if (aligned >= BLOCK_SIZE_MAX) return 0;
    return aligned < BLOCK_SIZE_MIN ? BLOCK_SIZE_MIN : aligned;
  }

  // ---------------- size class mapping ----------------
  struct Index {
    int32_t fl, sl;
  };

  static Index m_mappingInsert(size_t size) noexcept {
    int32_t fl, sl;
    if (size < SMALL_BLOCK_SIZE) {
      fl = 0;
      sl = static_cast<int32_t>(size / (SMALL_BLOCK_SIZE / SL_INDEX_COUNT));
    } else {
      fl = m_flsSize(size);
      sl = static_cast<int32_t>((size >> (fl - SL_INDEX_COUNT_LOG2)) ^
                                (size_t{1} << SL_INDEX_COUNT_LOG2));
      fl -= static_cast<int32_t>(FL_INDEX_SHIFT - 1);
    }
    return {fl, sl};
  }

  static size_t m_mappingRound(size_t size) noexcept {
    if (size >= SMALL_BLOCK_SIZE) {
      size += (size_t{1} << (m_flsSize(size) - SL_INDEX_COUNT_LOG2)) - 1;
    }
    return size;
  }

  // Rounds up to the next block size (for allocations).
  static Index m_mappingSearch(size_t size) noexcept {
    return m_mappingInsert(m_mappingRound(size));
  }

  BlockHeader* m_searchSuitableBlock(Index& idx) noexcept {
    uint32_t sl_map = m_sl_bitmap[idx.fl] & (~uint32_t{0} << idx.sl);
    if (sl_map == 0) {
      // No block exists. Search in the next largest first-level list.
      const uint32_t fl_map = m_fl_bitmap & (~uint32_t{0} << (idx.fl + 1));
      if (fl_map == 0) return nullptr;  // memory exhausted
      idx.fl = m_ffs(fl_map);
      sl_map = m_sl_bitmap[idx.fl];
    }
    idx.sl = m_ffs(sl_map);
    return m_blocks[idx.fl][idx.sl];
  }

  // ---------------- free lists ----------------
  void m_removeFreeBlock(BlockHeader* b, int32_t fl, int32_t sl) noexcept {
    BlockHeader* prev = b->prev_free;
    BlockHeader* next = b->next_free;
    next->prev_free = prev;
    prev->next_free = next;

    if (m_blocks[fl][sl] == b) {
      m_blocks[fl][sl] = next;
      if (next == &m_block_null) {
        m_sl_bitmap[fl] &= ~(uint32_t{1} << sl);
        if (m_sl_bitmap[fl] == 0) m_fl_bitmap &= ~(uint32_t{1} << fl);
      }
    }
  }

  void m_insertFreeBlock(BlockHeader* b, int32_t fl, int32_t sl) noexcept {
    BlockHeader* current = m_blocks[fl][sl];
    b->next_free = current;
    b->prev_free = &m_block_null;
    current->prev_free = b;

    m_blocks[fl][sl] = b;
    m_fl_bitmap |= uint32_t{1} << fl;
    m_sl_bitmap[fl] |= uint32_t{1} << sl;
  }

  void m_blockRemove(BlockHeader* b) noexcept {
    auto [fl, sl] = m_mappingInsert(m_size(b));
    m_removeFreeBlock(b, fl, sl);
  }

  void m_blockInsert(BlockHeader* b) noexcept {
    auto [fl, sl] = m_mappingInsert(m_size(b));
    m_insertFreeBlock(b, fl, sl);
  }

  // ---------------- split / merge ----------------
  static bool m_canSplit(BlockHeader* b, size_t size) noexcept {
    return m_size(b) >= sizeof(BlockHeader) + size;
  }

  // Split a block into two, the second of which is free.
  static BlockHeader* m_split(BlockHeader* b, size_t size) noexcept {
    BlockHeader* remaining = m_offsetToBlock(m_blockToPtr(b), size - BLOCK_HEADER_OVERHEAD);
    const size_t remain_size = m_size(b) - (size + BLOCK_HEADER_OVERHEAD);
    m_setSize(remaining, remain_size);
    m_setSize(b, size);
    m_markAsFree(remaining);
    return remaining;
  }

  // Absorb a free block's storage into an adjacent previous free block.
  static BlockHeader* m_absorb(BlockHeader* prev, BlockHeader* b) noexcept {
    prev->size += m_size(b) + BLOCK_HEADER_OVERHEAD;  // leaves flags untouched
    (void)m_linkNext(prev);
    return prev;
  }

  BlockHeader* m_mergePrev(BlockHeader* b) noexcept {
    if (m_isPrevFree(b)) {
      BlockHeader* prev = m_prev(b);
      m_blockRemove(prev);
      b = m_absorb(prev, b);
    }
    return b;
  }

  BlockHeader* m_mergeNext(BlockHeader* b) noexcept {
    BlockHeader* next = m_next(b);
    if (m_isFree(next)) {
      m_blockRemove(next);
      b = m_absorb(b, next);
    }
    return b;
  }

  // Trim trailing space off a free block, return it to the pool.
  void m_trimFree(BlockHeader* b, size_t size) noexcept {
    if (m_canSplit(b, size)) {
      BlockHeader* remaining = m_split(b, size);
      (void)m_linkNext(b);
      m_setPrevFree(remaining);
      m_blockInsert(remaining);
    }
  }

  // Trim trailing space off a used block, return it to the pool.
  void m_trimUsed(BlockHeader* b, size_t size) noexcept {
    if (m_canSplit(b, size)) {
      BlockHeader* remaining = m_split(b, size);
      m_setPrevUsed(remaining);
      remaining = m_mergeNext(remaining);  // next may be free: coalesce
      m_blockInsert(remaining);
    }
  }

  // Trim leading space, return it to the pool; returns the second block.
  BlockHeader* m_trimFreeLeading(BlockHeader* b, size_t size) noexcept {
    BlockHeader* remaining = b;
    if (m_canSplit(b, size)) {
      remaining = m_split(b, size - BLOCK_HEADER_OVERHEAD);
      m_setPrevFree(remaining);
      (void)m_linkNext(b);
      m_blockInsert(b);
    }
    return remaining;
  }

  BlockHeader* m_locateFree(size_t size) noexcept {
    if (size == 0) return nullptr;
    Index idx = m_mappingSearch(size);
    // mapping_search can round excessively large sizes off the end of the table.
    if (idx.fl >= static_cast<int32_t>(FL_INDEX_COUNT)) return nullptr;
    BlockHeader* b = m_searchSuitableBlock(idx);
    if (b) m_removeFreeBlock(b, idx.fl, idx.sl);
    return b;
  }

  void* m_prepareUsed(BlockHeader* b, size_t size) noexcept {
    m_trimFree(b, size);
    m_markAsUsed(b);
    return m_blockToPtr(b);
  }

  // ---------------- pools ----------------
  void m_poolAdd(unsigned char* mem, size_t len) noexcept {
    const size_t pool_bytes = m_alignDown(len - POOL_OVERHEAD, ALIGN_SIZE);

    // Offset the first block so its prev_phys_block falls outside the pool -
    // it will never be used because the "previous" block is marked used.
    BlockHeader* block = m_offsetToBlockBackwards(mem, BLOCK_HEADER_OVERHEAD);
    block->size = 0;
    m_setSize(block, pool_bytes);
    m_setFree(block);
    m_setPrevUsed(block);
    m_blockInsert(block);

    // Zero-size sentinel block at the end.
    BlockHeader* next = m_linkNext(block);
    next->size = 0;
    m_setUsed(next);
    m_setPrevFree(next);
  }

  bool m_grow(size_t aligned_size) noexcept {
    if (m_grow_size == 0 || !m_backing) return false;

    // The search rounds the request *up* to the next size class, so the new
    // pool's free block must be at least that rounded size or it would land
    // in a lower bin and never be found. (Odin instead OOMs whenever the
    // request exceeds new_pool_size; here big requests get a big pool.)
    const size_t needed_block = m_alignUp(m_mappingRound(aligned_size), ALIGN_SIZE);
    size_t usable = needed_block > m_grow_size ? needed_block : m_grow_size;
    if (usable > BLOCK_SIZE_MAX) return false;

    const size_t raw_len = POOL_RECORD_SIZE + m_alignUp(usable + POOL_OVERHEAD, ALIGN_SIZE);
    void* raw = m_backing->allocate(raw_len, alignof(std::max_align_t));
    if (!raw) return false;

    Pool* rec = ::new (raw) Pool{};
    rec->data = static_cast<unsigned char*>(raw) + POOL_RECORD_SIZE;
    rec->len = raw_len - POOL_RECORD_SIZE;
    rec->raw = raw;

    Pool* tail = &m_pool;
    while (tail->next) tail = tail->next;
    tail->next = rec;

    m_poolAdd(rec->data, rec->len);
    return true;
  }

  void* m_allocNonZeroed(size_t size, size_t align) noexcept {
    const size_t adjust = m_adjustRequestSize(size, ALIGN_SIZE);
    if (adjust == 0) return nullptr;

    const size_t size_with_gap = m_adjustRequestSize(adjust + align + GAP_MINIMUM, align);
    const size_t aligned_size = align > ALIGN_SIZE ? size_with_gap : adjust;
    if (aligned_size == 0) return nullptr;

    BlockHeader* block = m_locateFree(aligned_size);
    if (!block) {
      if (!m_grow(aligned_size)) return nullptr;
      block = m_locateFree(aligned_size);
      if (!block) return nullptr;
    }

    void* ptr = m_blockToPtr(block);
    void* aligned = m_alignPtr(ptr, align);
    size_t gap = static_cast<size_t>(static_cast<unsigned char*>(aligned) -
                                     static_cast<unsigned char*>(ptr));

    // If gap is too small to hold a free block header, bump to the next aligned spot.
    if (gap != 0 && gap < GAP_MINIMUM) {
      const size_t gap_remain = GAP_MINIMUM - gap;
      const size_t offset = gap_remain > align ? gap_remain : align;
      void* next_aligned = static_cast<unsigned char*>(aligned) + offset;
      aligned = m_alignPtr(next_aligned, align);
      gap = static_cast<size_t>(static_cast<unsigned char*>(aligned) -
                                static_cast<unsigned char*>(ptr));
    }

    if (gap != 0) block = m_trimFreeLeading(block, gap);

    return m_prepareUsed(block, adjust);
  }
};
