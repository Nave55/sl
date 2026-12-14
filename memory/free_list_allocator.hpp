#pragma once

/*
  General-purpose free-list allocator over a fixed buffer.

  - Free blocks form a singly linked list kept sorted by address, stored inside
    the free memory itself, so freeing coalesces with both neighbours.
  - Each allocation is preceded by a small header {block_size, padding}.
  - Policy: FirstFit (fast, default) or BestFit (less fragmentation).
  - allocate/free are O(number of free blocks). If you need O(1), use TLSF.

  Usage:
    FreeListAllocator fl(1 * MB);                         // owns its buffer
    FreeListAllocator fl2(buf, sizeof(buf), FreeListAllocator::Policy::BestFit);
*/

#include <cstddef>
#include <cstdint>
#include <cstring>
#include "allocator.hpp"

class FreeListAllocator final : public MemoryAllocator {
public:
  enum class Policy { FirstFit, BestFit };

private:
  struct FreeNode {
    size_t size;  // whole block size, including any header space
    FreeNode* next;
  };

  struct AllocHeader {
    size_t block_size;  // whole block size
    size_t padding;     // bytes from block start to user pointer
  };

  // Every block start and block size is a multiple of this.
  static constexpr size_t GRANULE = alignof(std::max_align_t) > 16 ? alignof(std::max_align_t) : 16;
  static constexpr size_t MIN_BLOCK = alignForwardSize(sizeof(FreeNode), GRANULE);
  static_assert(sizeof(AllocHeader) <= GRANULE);

  unsigned char* m_buf = nullptr;
  size_t m_len = 0;
  size_t m_used = 0;
  FreeNode* m_head = nullptr;
  bool m_owned = false;

public:
  Policy policy = Policy::FirstFit;
  bool zero_memory = true;

  explicit FreeListAllocator(size_t size = MB, Policy p = Policy::FirstFit) noexcept
      : m_len{alignForwardSize(size, GRANULE)},
        m_owned{true},
        policy{p} {
    if (m_len < MIN_BLOCK) panic("FreeListAllocator: buffer too small");
    m_buf =
        static_cast<unsigned char*>(::operator new(m_len, std::align_val_t{GRANULE}, std::nothrow));
    if (!m_buf) panic("FreeListAllocator: out of memory");
    freeAll();
  }

  FreeListAllocator(void* buf, size_t len, Policy p = Policy::FirstFit) noexcept
      : policy{p} {
    // trim the buffer to granule alignment on both ends
    const uintptr_t start = alignForwardUintptr(reinterpret_cast<uintptr_t>(buf), GRANULE);
    const uintptr_t end = reinterpret_cast<uintptr_t>(buf) + len;
    if (end < start + MIN_BLOCK) panic("FreeListAllocator: buffer too small");
    m_buf = reinterpret_cast<unsigned char*>(start);
    m_len = (end - start) & ~(GRANULE - 1);
    freeAll();
  }

  ~FreeListAllocator() noexcept {
    if (m_owned) ::operator delete(m_buf, std::align_val_t{GRANULE});
  }

  FreeListAllocator(const FreeListAllocator&) = delete;
  FreeListAllocator& operator=(const FreeListAllocator&) = delete;
  FreeListAllocator(FreeListAllocator&&) = delete;
  FreeListAllocator& operator=(FreeListAllocator&&) = delete;

  void freeAll() noexcept {
    m_used = 0;
    m_head = reinterpret_cast<FreeNode*>(m_buf);
    m_head->size = m_len;
    m_head->next = nullptr;
  }

  void* allocate(size_t size, size_t alignment = DEFAULT_ALIGNMENT) noexcept override {
    if (size == 0) return nullptr;
    if (alignment == 0) alignment = 1;
    if (!isPowerOfTwo(alignment)) panic("FreeListAllocator: alignment must be a power of two");
    if (alignment < alignof(AllocHeader)) alignment = alignof(AllocHeader);
    if (size > m_len) return nullptr;

    FreeNode* prev = nullptr;
    FreeNode* node = nullptr;
    size_t padding = 0, required = 0;
    if (!m_find(size, alignment, prev, node, padding, required)) return nullptr;

    // Split off the tail if it can hold a free node, else hand out the whole block.
    const size_t remaining = node->size - required;
    FreeNode* after = node->next;
    if (remaining >= MIN_BLOCK) {
      auto* tail = reinterpret_cast<FreeNode*>(reinterpret_cast<unsigned char*>(node) + required);
      tail->size = remaining;
      tail->next = after;
      after = tail;
    } else {
      required = node->size;
    }
    if (prev)
      prev->next = after;
    else
      m_head = after;

    unsigned char* user = reinterpret_cast<unsigned char*>(node) + padding;
    auto* hdr = reinterpret_cast<AllocHeader*>(user - sizeof(AllocHeader));
    hdr->block_size = required;
    hdr->padding = padding;
    m_used += required;

    if (zero_memory) std::memset(user, 0, size);
    return user;
  }

  void free(void* ptr) noexcept override {
    if (!ptr) return;
    AllocHeader* hdr = m_header(ptr);
    unsigned char* start = static_cast<unsigned char*>(ptr) - hdr->padding;
    const size_t block_size = hdr->block_size;
    m_used -= block_size;
    m_insertFree(start, block_size);
  }

  void* resize(void* ptr, size_t old_size, size_t new_size,
               size_t alignment = DEFAULT_ALIGNMENT) noexcept override {
    if (!ptr) return allocate(new_size, alignment);
    if (new_size == 0) {
      free(ptr);
      return nullptr;
    }
    if (alignment == 0) alignment = 1;

    AllocHeader* hdr = m_header(ptr);
    unsigned char* start = static_cast<unsigned char*>(ptr) - hdr->padding;
    const size_t capacity = hdr->block_size - hdr->padding;  // usable bytes in place
    const bool aligned_ok = reinterpret_cast<uintptr_t>(ptr) % alignment == 0;
    if (old_size == 0 || old_size > capacity) old_size = capacity;

    if (aligned_ok) {
      const size_t want = alignForwardSize(hdr->padding + new_size, GRANULE);

      if (want <= hdr->block_size) {
        // Fits in the current block (grow into slack, or shrink).
        if (zero_memory && new_size > old_size)
          std::memset(static_cast<unsigned char*>(ptr) + old_size, 0, new_size - old_size);
        // Give the tail back if it is big enough.
        const size_t spare = hdr->block_size - want;
        if (spare >= MIN_BLOCK) {
          hdr->block_size = want;
          m_used -= spare;
          m_insertFree(start + want, spare);
        }
        return ptr;
      }

      // Grow in place if the physically next block is free and big enough.
      unsigned char* end = start + hdr->block_size;
      FreeNode* prev = nullptr;
      FreeNode* n = m_head;
      while (n && reinterpret_cast<unsigned char*>(n) < end) {
        prev = n;
        n = n->next;
      }
      if (n && reinterpret_cast<unsigned char*>(n) == end && hdr->block_size + n->size >= want) {
        const size_t total = hdr->block_size + n->size;
        const size_t spare = total - want;
        FreeNode* after = n->next;
        size_t new_block = total;
        if (spare >= MIN_BLOCK) {
          auto* tail = reinterpret_cast<FreeNode*>(start + want);
          tail->size = spare;
          tail->next = after;
          after = tail;
          new_block = want;
        }
        if (prev)
          prev->next = after;
        else
          m_head = after;
        m_used += new_block - hdr->block_size;
        hdr->block_size = new_block;
        if (zero_memory)
          std::memset(static_cast<unsigned char*>(ptr) + old_size, 0, new_size - old_size);
        return ptr;
      }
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
    return m_len - GRANULE;
  }
  AllocType getType() const noexcept override {
    return AllocType::FreeList;
  }

  size_t getUsed() const noexcept {
    return m_used;
  }
  size_t getSize() const noexcept {
    return m_len;
  }
  size_t getFree() const noexcept {
    return m_len - m_used;
  }
  size_t freeBlockCount() const noexcept {
    size_t n = 0;
    for (FreeNode* f = m_head; f; f = f->next) ++n;
    return n;
  }
  size_t largestFreeBlock() const noexcept {
    size_t best = 0;
    for (FreeNode* f = m_head; f; f = f->next) best = f->size > best ? f->size : best;
    return best;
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

  // Checks list ordering, bounds, coalescing and byte accounting.
  bool checkIntegrity() const noexcept {
    size_t free_bytes = 0;
    unsigned char* prev_end = nullptr;
    for (FreeNode* f = m_head; f; f = f->next) {
      auto* p = reinterpret_cast<unsigned char*>(f);
      if (p < m_buf || p + f->size > m_buf + m_len) return false;
      if (f->size < MIN_BLOCK || f->size % GRANULE) return false;
      if (prev_end && p <= prev_end) return false;  // unsorted or adjacent (not coalesced)
      prev_end = p + f->size;
      free_bytes += f->size;
    }
    return free_bytes + m_used == m_len;
  }

private:
  AllocHeader* m_header(void* ptr) const noexcept {
    auto* p = static_cast<unsigned char*>(ptr);
    if (p < m_buf + sizeof(AllocHeader) || p >= m_buf + m_len)
      panic("FreeListAllocator: pointer not from this allocator");
    return reinterpret_cast<AllocHeader*>(p - sizeof(AllocHeader));
  }

  static size_t m_paddingFor(FreeNode* node, size_t alignment) noexcept {
    const uintptr_t base = reinterpret_cast<uintptr_t>(node);
    const uintptr_t user = alignForwardUintptr(base + sizeof(AllocHeader), alignment);
    return user - base;
  }

  bool m_find(size_t size, size_t alignment, FreeNode*& out_prev, FreeNode*& out_node,
              size_t& out_padding, size_t& out_required) const noexcept {
    FreeNode* prev = nullptr;
    bool found = false;
    for (FreeNode* n = m_head; n; prev = n, n = n->next) {
      const size_t padding = m_paddingFor(n, alignment);
      if (size > SIZE_MAX - padding - GRANULE) return false;
      size_t required = alignForwardSize(padding + size, GRANULE);
      if (required < MIN_BLOCK) required = MIN_BLOCK;
      if (n->size < required) continue;

      if (!found || n->size < out_node->size) {
        out_prev = prev;
        out_node = n;
        out_padding = padding;
        out_required = required;
        found = true;
        if (policy == Policy::FirstFit || n->size == required) break;
      }
    }
    return found;
  }

  // Insert a free block in address order, coalescing with neighbours.
  void m_insertFree(unsigned char* start, size_t size) noexcept {
    auto* node = reinterpret_cast<FreeNode*>(start);
    node->size = size;

    FreeNode* prev = nullptr;
    FreeNode* next = m_head;
    while (next && reinterpret_cast<unsigned char*>(next) < start) {
      prev = next;
      next = next->next;
    }
    if (next && reinterpret_cast<unsigned char*>(next) == start)
      panic("FreeListAllocator: double free");
    if (prev && reinterpret_cast<unsigned char*>(prev) + prev->size > start)
      panic("FreeListAllocator: double free / corrupt header");

    node->next = next;
    if (prev)
      prev->next = node;
    else
      m_head = node;

    // coalesce with next
    if (next && start + node->size == reinterpret_cast<unsigned char*>(next)) {
      node->size += next->size;
      node->next = next->next;
    }
    // coalesce with prev
    if (prev && reinterpret_cast<unsigned char*>(prev) + prev->size == start) {
      prev->size += node->size;
      prev->next = node->next;
    }
  }
};
