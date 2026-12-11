#pragma once

#include <cstdlib>
#include "allocator.hpp"

// *******************************************************
//                      Heap Allocator
// *******************************************************

// malloc/realloc/free. These only guarantee alignof(std::max_align_t); asking
// for more used to be silently ignored, now it panics instead of handing back
// misaligned memory.
struct HeapAllocator final : public MemoryAllocator {
  HeapAllocator() = default;
  ~HeapAllocator() = default;
  HeapAllocator(const HeapAllocator&) = delete;
  HeapAllocator(HeapAllocator&&) = delete;
  HeapAllocator& operator=(const HeapAllocator&) = delete;
  HeapAllocator& operator=(HeapAllocator&&) = delete;

  void* allocate(size_t bytes, size_t alignment = 0) noexcept override {
    if (alignment > alignof(std::max_align_t)) panic("HeapAllocator: over-aligned request");
    return std::malloc(bytes);
  }

  template <typename T>
  T* alloc(const T& val) noexcept {
    void* mem = allocate(sizeof(T), alignof(T));
    if (!mem) return nullptr;
    return ::new (mem) T(val);  // construct, don't assign into raw memory
  }

  void* resize(void* old_ptr, size_t, size_t new_size, size_t alignment = 0) noexcept override {
    if (alignment > alignof(std::max_align_t)) panic("HeapAllocator: over-aligned request");
    return std::realloc(old_ptr, new_size);
  }

  void free(void* ptr) noexcept override {
    std::free(ptr);
  }

  bool canResize() const noexcept override {
    return true;
  }

  bool canAlwaysFree() const noexcept override {
    return true;
  }

  size_t getChunkSize() const noexcept override {
    return SIZE_MAX;
  }

  AllocType getType() const noexcept override {
    return AllocType::Heap;
  }

  template <typename T>
  void destroy(T* ptr) {
    if (!ptr) return;

    ptr->~T();
    free(ptr);
  }
};

// Process-wide default allocator used by containers. Define it in exactly one .cpp:
//   HeapAllocator heap_alloc;
extern HeapAllocator heap_alloc;
