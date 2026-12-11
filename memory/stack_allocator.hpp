#pragma once

#include <cstdio>
#include <cstring>
#include <new>
#include "allocator.hpp"

// *******************************************************
//                  Stack Allocator
// *******************************************************

// Stack header stored immediately before the returned user pointer
struct StackHeader {
  size_t prev_offset;  // previous top of stack
  size_t padding;      // padding before user pointer
  size_t alloc_size;   // size of allocation
};

class StackAllocator final : public MemoryAllocator {
  friend class TempStack;

private:
  unsigned char* m_buf = nullptr;
  size_t m_buf_len = 0;
  size_t m_curr_off = 0;

public:
  explicit StackAllocator(size_t buf_size = MB) noexcept
      : m_buf_len{buf_size} {
    m_buf = static_cast<unsigned char*>(
        ::operator new[](m_buf_len, std::align_val_t{DEFAULT_ALIGNMENT}));
  }

  ~StackAllocator() {
    ::operator delete[](m_buf, std::align_val_t{DEFAULT_ALIGNMENT});
  }

  StackAllocator(const StackAllocator&) = delete;
  StackAllocator(StackAllocator&&) = delete;
  StackAllocator& operator=(const StackAllocator&) = delete;
  StackAllocator& operator=(StackAllocator&&) = delete;

  void* allocate(size_t size, size_t alignment = DEFAULT_ALIGNMENT) noexcept override {
    if (size == 0) panic("Size must be greater than zero");
    if (alignment == 0) alignment = 1;
    if (!isPowerOfTwo(alignment)) panic("Must be a power of two");
    // The header sits right before the user pointer, so the user pointer must
    // be at least header-aligned or writing the header is misaligned (UB).
    if (alignment < alignof(StackHeader)) alignment = alignof(StackHeader);

    const uintptr_t base = reinterpret_cast<uintptr_t>(m_buf);
    const uintptr_t curr_addr = base + m_curr_off;

    const size_t header_size = sizeof(StackHeader);
    const size_t padding = m_calcPaddingWithHeader(curr_addr, alignment, header_size);

    const size_t new_offset = m_curr_off + padding;
    if (new_offset < m_curr_off || new_offset > m_buf_len) return nullptr;

    const size_t end_offset = new_offset + size;
    if (end_offset < new_offset || end_offset > m_buf_len) return nullptr;

    const uintptr_t user_addr = base + new_offset;

    auto header = reinterpret_cast<StackHeader*>(user_addr - header_size);
    header->prev_offset = m_curr_off;
    header->padding = padding;
    header->alloc_size = size;

    m_curr_off = end_offset;

    return std::memset(reinterpret_cast<void*>(user_addr), 0, size);
  }

  template <typename T>
  T* alloc(size_t count = 1, size_t alignment = alignof(T)) noexcept {
    if (count > SIZE_MAX / sizeof(T)) return nullptr;

    void* p = allocate(sizeof(T) * count, alignment);
    return static_cast<T*>(p);
  }

  void* resize(void* old_ptr, size_t /*old_size*/, size_t new_size,
               size_t alignment = DEFAULT_ALIGNMENT) noexcept override {
    if (!old_ptr) return allocate(new_size, alignment);
    if (new_size == 0) {
      free(old_ptr);
      return nullptr;
    }

    StackHeader* header = m_headerFor(old_ptr, "resize");

    const size_t block_start = header->prev_offset + header->padding;
    const size_t block_size = header->alloc_size;
    const size_t block_end = block_start + block_size;

    // Top-of-stack: grow/shrink in place
    if (block_end == m_curr_off) {
      if (new_size <= block_size) {
        m_curr_off = block_start + new_size;
        header->alloc_size = new_size;
        return old_ptr;
      }

      size_t grow = new_size - block_size;
      if (grow <= m_buf_len - m_curr_off) {
        std::memset(m_buf + m_curr_off, 0, grow);
        m_curr_off += grow;
        header->alloc_size = new_size;
        return old_ptr;
      }
    } else if (new_size <= block_size) {
      // Not on top, but shrinking: just keep the block.
      return old_ptr;
    }

    // Fallback
    void* new_ptr = allocate(new_size, alignment);
    if (!new_ptr) return nullptr;

    std::memmove(new_ptr, old_ptr, block_size < new_size ? block_size : new_size);
    return new_ptr;
  }

  void free(void* ptr) noexcept override {
    if (!ptr) return;

    StackHeader* header = m_headerFor(ptr, "free");
    const uintptr_t base = reinterpret_cast<uintptr_t>(m_buf);
    const uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);

    const size_t block_start = header->prev_offset + header->padding;
    if (base + block_start != addr) panic("Header mismatch");

    // LIFO check
    if (addr + header->alloc_size != base + m_curr_off) panic("Out-of-order free");

    m_curr_off = header->prev_offset;
  }

  void freeAll() noexcept {
    m_curr_off = 0;
  }

  size_t getMarker() const noexcept {
    return m_curr_off;
  }

  void freeToMarker(size_t marker) noexcept {
    if (marker > m_curr_off) panic("Invalid marker");
    m_curr_off = marker;
  }

  void info() {
    std::printf("Current Offset: %zu\n", m_curr_off);
    std::printf("Size of Arena: %zu\n", m_buf_len);
  }

  bool canResize() const noexcept override {
    return true;
  }

  bool canAlwaysFree() const noexcept override {
    return false;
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
    return AllocType::Stack;
  }

  template <typename T>
  void destroy(T* ptr) {
    if (!ptr) return;

    ptr->~T();
    free(ptr);
  }

private:
  StackHeader* m_headerFor(void* ptr, const char* what) const noexcept {
    const uintptr_t base = reinterpret_cast<uintptr_t>(m_buf);
    const uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
    if (!(base + sizeof(StackHeader) <= addr && addr <= base + m_buf_len)) {
      std::fprintf(stderr, "StackAllocator::%s: ", what);
      panic("Pointer out of bounds");
    }
    auto* header = reinterpret_cast<StackHeader*>(addr - sizeof(StackHeader));
    if (header->padding > m_buf_len) panic("Padding is > m_buf_len");
    if (header->prev_offset > m_curr_off) panic("prev_off > m_curr_off");
    return header;
  }

  static constexpr size_t m_calcPaddingWithHeader(uintptr_t ptr, size_t alignment,
                                                  size_t header_size) noexcept {
    const size_t modulo = ptr & (alignment - 1);
    size_t padding = (modulo == 0) ? 0 : (alignment - modulo);

    if (padding < header_size) {
      size_t needed = header_size - padding;
      padding += ((needed + alignment - 1) / alignment) * alignment;
    }

    return padding;
  }
};

class TempStack {
private:
  StackAllocator& m_stack;
  size_t m_curr_offset;

public:
  explicit TempStack(StackAllocator& stack)
      : m_stack{stack},
        m_curr_offset{stack.m_curr_off} {}

  ~TempStack() {
    m_stack.m_curr_off = m_curr_offset;
  }

  TempStack(const TempStack&) = delete;
  TempStack& operator=(const TempStack&) = delete;
};
