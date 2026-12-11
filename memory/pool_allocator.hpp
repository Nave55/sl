#pragma once

#include <cstring>
#include <new>
#include "allocator.hpp"

// ********************************************
//                 Pool Allocator
// ********************************************

struct PoolFreeNode {
  PoolFreeNode* next;
};

class PoolAllocator final : public MemoryAllocator {
private:
  unsigned char* m_buf = nullptr;
  size_t m_buf_len = 0;
  size_t m_chunk_size = 0;
  size_t m_chunk_align = 0;
  size_t m_free_count = 0;
  PoolFreeNode* m_head = nullptr;

public:
  explicit PoolAllocator(size_t buf_size = MB, size_t chunk_size = 64,
                         size_t chunk_alignment = alignof(std::max_align_t)) {
    if (buf_size == 0) panic("Buf size == 0");
    if (chunk_size == 0) panic("Chunk size == 0");
    if (!isPowerOfTwo(chunk_alignment)) panic("chunk_alignment must be power of two");
    if (chunk_alignment < alignof(PoolFreeNode)) chunk_alignment = alignof(PoolFreeNode);

    m_buf_len = buf_size;
    m_chunk_align = chunk_alignment;
    m_buf =
        static_cast<unsigned char*>(::operator new[](m_buf_len, std::align_val_t{m_chunk_align}));
    m_chunk_size = alignForwardSize(chunk_size, m_chunk_align);

    if (m_chunk_size < sizeof(PoolFreeNode)) panic("chunk_size too small for free list node");
    if (m_chunk_size > m_buf_len) panic("chunk_size larger than buffer");

    freeAll();
  }

  ~PoolAllocator() {
    // Must match the alignment used in operator new (was always max_align_t: UB).
    ::operator delete[](m_buf, std::align_val_t{m_chunk_align});
  }

  PoolAllocator(const PoolAllocator&) = delete;
  PoolAllocator(PoolAllocator&&) = delete;
  PoolAllocator& operator=(const PoolAllocator&) = delete;
  PoolAllocator& operator=(PoolAllocator&&) = delete;

  // size/alignment are checked rather than ignored: a request bigger than a
  // chunk or more aligned than the pool returns nullptr.
  void* allocate(size_t size = 0, size_t alignment = 0) noexcept override {
    if (size > m_chunk_size || alignment > m_chunk_align) return nullptr;
    if (!m_head) return nullptr;
    PoolFreeNode* node = m_head;
    m_head = node->next;
    --m_free_count;
    return std::memset(node, 0, m_chunk_size);
  }

  template <typename T>
  T* alloc(const T& val) {
    void* p = allocate(sizeof(T), alignof(T));
    if (!p) return nullptr;
    return ::new (p) T(val);
  }

  void free(void* ptr) noexcept override {
    if (!ptr) return;

    auto* p = static_cast<unsigned char*>(ptr);
    if (p < m_buf || p >= m_buf + m_buf_len || (p - m_buf) % m_chunk_size != 0) {
      panic("PoolAllocator::free: pointer not from this pool");
    }

    auto* node = static_cast<PoolFreeNode*>(ptr);
    node->next = m_head;
    m_head = node;
    ++m_free_count;
  }

  void freeAll() noexcept {
    m_head = nullptr;
    size_t count = m_buf_len / m_chunk_size;
    // push in reverse so chunks are handed out in ascending address order
    for (size_t i = count; i-- > 0;) {
      auto* node = reinterpret_cast<PoolFreeNode*>(m_buf + i * m_chunk_size);
      node->next = m_head;
      m_head = node;
    }
    m_free_count = count;
  }

  void* resize(void*, size_t, size_t, size_t) noexcept override {
    panic("Pool Can't resize");
  }

  bool canAlwaysFree() const noexcept override {
    return true;
  }

  bool canResize() const noexcept override {
    return false;
  }

  // O(1) now (was a list walk).
  size_t getUsed() const noexcept {
    return (m_buf_len / m_chunk_size - m_free_count) * m_chunk_size;
  }

  size_t getSize() const noexcept {
    return m_buf_len;
  }

  size_t getFree() const noexcept {
    return m_free_count * m_chunk_size;
  }

  size_t getChunkSize() const noexcept override {
    return m_chunk_size;
  }

  AllocType getType() const noexcept override {
    return AllocType::Pool;
  }

  template <typename T>
  void destroy(T* ptr) {
    if (!ptr) return;

    ptr->~T();
    free(ptr);
  }
};

