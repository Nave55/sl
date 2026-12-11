#pragma once

#include <cstdio>
#include <cstring>
#include <new>
#include "allocator.hpp"

// *******************************************************
//                   Arena Allocator
// *******************************************************

class ArenaAllocator final : public MemoryAllocator {
  friend class TempArena;

private:
  unsigned char* m_buf = nullptr;
  size_t m_buf_len = 0;
  size_t m_prev_off = 0;
  size_t m_curr_off = 0;

public:
  explicit ArenaAllocator(size_t buf_size = MB)
      : m_buf_len(buf_size) {
    m_buf = static_cast<unsigned char*>(
        ::operator new[](m_buf_len, std::align_val_t{DEFAULT_ALIGNMENT}));
  }

  ~ArenaAllocator() {
    ::operator delete[](m_buf, std::align_val_t{DEFAULT_ALIGNMENT});
  }

  ArenaAllocator(const ArenaAllocator&) = delete;
  ArenaAllocator(ArenaAllocator&&) = delete;
  ArenaAllocator& operator=(const ArenaAllocator&) = delete;
  ArenaAllocator& operator=(ArenaAllocator&&) = delete;

  void* allocate(size_t size, size_t alignment = DEFAULT_ALIGNMENT) noexcept override {
    if (size == 0) panic("Size must be greater than zero");
    if (alignment == 0) alignment = 1;
    // Alignment used to be silently clamped to 128, which returned
    // under-aligned memory. alignForward works on the address, so any
    // power of two is fine.

    const uintptr_t base = reinterpret_cast<uintptr_t>(m_buf);
    const uintptr_t aligned = alignForwardUintptr(base + m_curr_off, alignment);
    const size_t new_off = aligned - base;

    // overflow-safe bounds check
    if (new_off > m_buf_len || size > m_buf_len - new_off) panic("Arena out of memory");

    m_prev_off = new_off;
    m_curr_off = new_off + size;

    std::memset(m_buf + new_off, 0, size);
    return m_buf + new_off;
  }

  void* resize(void* old_ptr, size_t old_size, size_t new_size,
               size_t alignment = DEFAULT_ALIGNMENT) noexcept override {
    if (!old_ptr || old_size == 0) return allocate(new_size, alignment);

    unsigned char* p = static_cast<unsigned char*>(old_ptr);
    size_t off = static_cast<size_t>(p - m_buf);

    // In-place resize if this is the last allocation
    if (off == m_prev_off && new_size <= m_buf_len - m_prev_off) {
      if (new_size > old_size) std::memset(p + old_size, 0, new_size - old_size);
      m_curr_off = m_prev_off + new_size;
      return p;
    }

    // A shrink can always reuse the block.
    if (new_size <= old_size) return p;

    void* newp = allocate(new_size, alignment);
    std::memcpy(newp, old_ptr, old_size);
    return newp;
  }

  // Individual frees are not supported; use freeAll or TempArena.
  void free(void*) noexcept override {
    panic("Arena Can't use free");
  }

  void freeAll() noexcept {
    m_prev_off = m_curr_off = 0;
  }

  template <typename T>
  T* alloc(size_t count = 1, size_t alignment = alignof(T)) noexcept {
    if (count > SIZE_MAX / sizeof(T)) return nullptr;
    return static_cast<T*>(allocate(sizeof(T) * count, alignment));
  }

  template <typename Old, typename New>
  New* resizeTyped(Old* old_mem, size_t old_count = 1, size_t new_count = 1,
                   size_t alignment = alignof(New)) noexcept {
    return static_cast<New*>(
        resize(old_mem, sizeof(Old) * old_count, sizeof(New) * new_count, alignment));
  }

  void info() {
    std::printf("Current Offset: %zu\n", m_curr_off);
    std::printf("Previous Offset: %zu\n", m_prev_off);
    std::printf("Size of Arena: %zu\n", m_buf_len);
  }

  bool canAlwaysFree() const noexcept override {
    return false;
  }

  bool canResize() const noexcept override {
    return true;
  }

  size_t getUsed() const noexcept {
    return m_curr_off;
  }

  size_t getSize() const noexcept {
    return m_buf_len;
  }

  size_t getFree() const noexcept {
    return getSize() - getUsed();
  }

  size_t getChunkSize() const noexcept override {
    return m_buf_len;
  }

  AllocType getType() const noexcept override {
    return AllocType::Arena;
  }
};

// TempArena (checkpoint / rollback)
class TempArena {
private:
  ArenaAllocator& arena;
  size_t m_prev_off, m_curr_off;

public:
  explicit TempArena(ArenaAllocator& a)
      : arena(a),
        m_prev_off(a.m_prev_off),
        m_curr_off(a.m_curr_off) {}

  ~TempArena() {
    arena.m_prev_off = m_prev_off;
    arena.m_curr_off = m_curr_off;
  }

  TempArena(const TempArena&) = delete;
  TempArena& operator=(const TempArena&) = delete;
};
