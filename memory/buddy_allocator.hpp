#pragma once

/*
  Binary buddy allocator.

  The arena is a power of two. Blocks are min_block << order bytes. Each order
  has an intrusive doubly linked free list, so allocate/free are O(log n):
    - allocate: take the smallest non-empty order >= needed, split down.
    - free:     while the buddy (addr XOR block size) is free and the same
                order, unlink it and merge.

  Every block starts with an 8-byte {order, is_free} tag, and the 8 bytes just
  before the user pointer store its offset from the block start, so arbitrary
  power-of-two alignments work.

  Internal fragmentation is up to ~50% (sizes round up to a power of two); the
  payoff is very cheap, predictable coalescing.

  Usage:
    BuddyAllocator b(1 * MB);          // rounds up to a power of two
    BuddyAllocator b2(1 * MB, 64);     // min block 64 bytes
*/

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "allocator.hpp"

class BuddyAllocator final : public MemoryAllocator {
private:
  struct Block {
    uint32_t order;
    uint32_t is_free;
    Block* next;  // only valid while free
    Block* prev;  // only valid while free
  };

  static constexpr size_t HEADER = 16;  // tag + back-offset; keeps user ptrs 16-aligned
  static constexpr size_t MAX_ORDERS = 48;
  static constexpr size_t BASE_ALIGN = 64;

  unsigned char* m_base = nullptr;
  size_t m_total = 0;
  size_t m_min_block = 0;
  uint32_t m_max_order = 0;
  size_t m_used = 0;
  Block* m_free[MAX_ORDERS]{};
  bool m_owned = false;

public:
  bool zero_memory = true;

  explicit BuddyAllocator(size_t size = MB, size_t min_block = 32) noexcept
      : m_owned{true} {
    m_init(nullptr, std::bit_ceil(size < min_block ? min_block : size), min_block);
  }

  // Uses the largest power-of-two prefix of `buf`.
  BuddyAllocator(void* buf, size_t len, size_t min_block = 32) noexcept {
    if (reinterpret_cast<uintptr_t>(buf) % 16 != 0)
      panic("BuddyAllocator: buffer must be 16-aligned");
    if (len < min_block) panic("BuddyAllocator: buffer too small");
    m_init(static_cast<unsigned char*>(buf), std::bit_floor(len), min_block);
  }

  ~BuddyAllocator() noexcept {
    if (m_owned) ::operator delete(m_base, std::align_val_t{BASE_ALIGN});
  }

  BuddyAllocator(const BuddyAllocator&) = delete;
  BuddyAllocator& operator=(const BuddyAllocator&) = delete;
  BuddyAllocator(BuddyAllocator&&) = delete;
  BuddyAllocator& operator=(BuddyAllocator&&) = delete;

  void freeAll() noexcept {
    for (auto& head : m_free) head = nullptr;
    m_used = 0;
    m_push(reinterpret_cast<Block*>(m_base), m_max_order);
  }

  void* allocate(size_t size, size_t alignment = DEFAULT_ALIGNMENT) noexcept override {
    if (size == 0) return nullptr;
    if (alignment == 0) alignment = 1;
    if (!isPowerOfTwo(alignment)) panic("BuddyAllocator: alignment must be a power of two");

    const uint32_t order = m_orderFor(size, alignment);
    if (order > m_max_order) return nullptr;

    // smallest non-empty order >= wanted
    uint32_t o = order;
    while (o <= m_max_order && !m_free[o]) ++o;
    if (o > m_max_order) return nullptr;

    Block* b = m_free[o];
    m_unlink(b);
    while (o > order) {  // split, freeing the upper halves
      --o;
      auto* upper =
          reinterpret_cast<Block*>(reinterpret_cast<unsigned char*>(b) + (m_min_block << o));
      m_push(upper, o);
    }
    b->order = order;
    b->is_free = 0;
    m_used += m_min_block << order;

    unsigned char* start = reinterpret_cast<unsigned char*>(b);
    unsigned char* user = reinterpret_cast<unsigned char*>(
        alignForwardUintptr(reinterpret_cast<uintptr_t>(start) + HEADER, alignment));
    const size_t offset = static_cast<size_t>(user - start);
    std::memcpy(user - sizeof(size_t), &offset, sizeof(offset));

    if (zero_memory) std::memset(user, 0, size);
    return user;
  }

  void free(void* ptr) noexcept override {
    if (!ptr) return;
    Block* b = m_blockFromUser(ptr);
    if (b->is_free) panic("BuddyAllocator: double free");
    uint32_t order = b->order;
    m_used -= m_min_block << order;

    while (order < m_max_order) {
      Block* buddy = m_buddyOf(b, order);
      if (!buddy->is_free || buddy->order != order) break;
      m_unlink(buddy);
      if (buddy < b) b = buddy;
      ++order;
    }
    m_push(b, order);
  }

  void* resize(void* ptr, size_t old_size, size_t new_size,
               size_t alignment = DEFAULT_ALIGNMENT) noexcept override {
    if (!ptr) return allocate(new_size, alignment);
    if (new_size == 0) {
      free(ptr);
      return nullptr;
    }
    if (alignment == 0) alignment = 1;

    Block* b = m_blockFromUser(ptr);
    size_t offset;
    std::memcpy(&offset, static_cast<unsigned char*>(ptr) - sizeof(size_t), sizeof(offset));
    const size_t capacity = (m_min_block << b->order) - offset;
    if (old_size == 0 || old_size > capacity) old_size = capacity;

    // Fits already (and not wasting more than half the block): keep it.
    const bool aligned_ok = reinterpret_cast<uintptr_t>(ptr) % alignment == 0;
    if (aligned_ok && new_size <= capacity &&
        (b->order == 0 || new_size + offset > (m_min_block << (b->order - 1)))) {
      if (zero_memory && new_size > old_size)
        std::memset(static_cast<unsigned char*>(ptr) + old_size, 0, new_size - old_size);
      return ptr;
    }

    void* np = allocate(new_size, alignment);
    if (!np) return nullptr;
    std::memcpy(np, ptr, old_size < new_size ? old_size : new_size);
    free(ptr);
    return np;
  }

  bool canResize() const noexcept override {
    return true;
  }
  bool canAlwaysFree() const noexcept override {
    return true;
  }
  size_t getChunkSize() const noexcept override {
    return m_total - HEADER;
  }
  AllocType getType() const noexcept override {
    return AllocType::Buddy;
  }

  size_t getUsed() const noexcept {
    return m_used;
  }
  size_t getSize() const noexcept {
    return m_total;
  }
  size_t getFree() const noexcept {
    return m_total - m_used;
  }
  size_t minBlock() const noexcept {
    return m_min_block;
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

  // Free-list consistency + byte accounting + no un-merged free buddies.
  bool checkIntegrity() const noexcept {
    size_t free_bytes = 0;
    for (uint32_t o = 0; o <= m_max_order; ++o) {
      Block* prev = nullptr;
      for (Block* b = m_free[o]; b; prev = b, b = b->next) {
        if (!b->is_free || b->order != o || b->prev != prev) return false;
        const size_t off = static_cast<size_t>(reinterpret_cast<unsigned char*>(b) - m_base);
        if (off % (m_min_block << o) != 0 || off >= m_total) return false;
        if (o < m_max_order) {
          Block* buddy = m_buddyOf(b, o);
          if (buddy->is_free && buddy->order == o) return false;  // should have merged
        }
        free_bytes += m_min_block << o;
      }
    }
    return free_bytes + m_used == m_total;
  }

private:
  void m_init(unsigned char* buf, size_t total, size_t min_block) noexcept {
    if (!isPowerOfTwo(min_block) || min_block < 32)
      panic("BuddyAllocator: min_block must be a power of two >= 32");
    m_total = total;
    m_min_block = min_block;
    m_max_order = static_cast<uint32_t>(std::countr_zero(total / min_block));
    if (m_max_order >= MAX_ORDERS) panic("BuddyAllocator: too many orders");
    if (buf) {
      m_base = buf;
    } else {
      m_base = static_cast<unsigned char*>(
          ::operator new(total, std::align_val_t{BASE_ALIGN}, std::nothrow));
      if (!m_base) panic("BuddyAllocator: out of memory");
    }
    freeAll();
  }

  uint32_t m_orderFor(size_t size, size_t alignment) const noexcept {
    // Worst-case span from block start to end of user data.
    size_t extra = HEADER;
    if (alignment > HEADER) extra = alignment;  // blocks >= alignment are aligned if base is
    if (alignment > BASE_ALIGN) extra = HEADER + alignment;  // base may not be aligned enough
    if (size > m_total) return UINT32_MAX;
    const size_t need = size + extra;
    if (need > m_total) return UINT32_MAX;
    size_t block = m_min_block;
    uint32_t order = 0;
    while (block < need) {
      block <<= 1;
      ++order;
    }
    return order;
  }

  Block* m_blockFromUser(void* ptr) const noexcept {
    auto* p = static_cast<unsigned char*>(ptr);
    if (p < m_base + HEADER || p >= m_base + m_total)
      panic("BuddyAllocator: pointer not from this allocator");
    size_t offset;
    std::memcpy(&offset, p - sizeof(size_t), sizeof(offset));
    if (offset < HEADER || offset > static_cast<size_t>(p - m_base))
      panic("BuddyAllocator: corrupt header");
    return reinterpret_cast<Block*>(p - offset);
  }

  Block* m_buddyOf(Block* b, uint32_t order) const noexcept {
    const size_t off = static_cast<size_t>(reinterpret_cast<unsigned char*>(b) - m_base);
    return reinterpret_cast<Block*>(m_base + (off ^ (m_min_block << order)));
  }

  void m_push(Block* b, uint32_t order) noexcept {
    b->order = order;
    b->is_free = 1;
    b->prev = nullptr;
    b->next = m_free[order];
    if (b->next) b->next->prev = b;
    m_free[order] = b;
  }

  void m_unlink(Block* b) noexcept {
    if (b->prev)
      b->prev->next = b->next;
    else
      m_free[b->order] = b->next;
    if (b->next) b->next->prev = b->prev;
    b->is_free = 0;
  }
};
