#pragma once

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "allocator.hpp"

// *******************************************************
//                   Tracking Allocator
// *******************************************************

// Uses a header to track allocations. The header is alignof(max_align_t) bytes
// (not 8) so the pointer handed back keeps malloc's 16-byte alignment.
struct TrackingAllocator final : public MemoryAllocator {
  static constexpr size_t HEADER = alignof(std::max_align_t);

  size_t user_bytes = 0;  // user bytes allocated
  size_t user_freed = 0;  // user bytes freed
  size_t heap_bytes = 0;  // total bytes allocated
  size_t heap_freed = 0;  // total bytes freed

  TrackingAllocator() = default;
  ~TrackingAllocator() = default;

  TrackingAllocator(const TrackingAllocator&) = delete;
  TrackingAllocator(TrackingAllocator&&) = delete;
  TrackingAllocator& operator=(const TrackingAllocator&) = delete;
  TrackingAllocator& operator=(TrackingAllocator&&) = delete;

  void* allocate(size_t bytes, size_t alignment = 0) noexcept override {
    if (alignment > HEADER) panic("TrackingAllocator: over-aligned request");
    auto* raw = static_cast<unsigned char*>(std::malloc(bytes + HEADER));
    if (!raw) return nullptr;

    std::memcpy(raw, &bytes, sizeof(bytes));
    user_bytes += bytes;
    heap_bytes += bytes + HEADER;
    return raw + HEADER;
  }

  template <typename T>
  T* alloc(const T& val) noexcept {
    void* mem = allocate(sizeof(T), alignof(T));
    if (!mem) return nullptr;
    return ::new (mem) T(val);
  }

  void* resize(void* old_ptr, size_t, size_t new_size, size_t alignment = 0) noexcept override {
    if (!old_ptr) return allocate(new_size, alignment);
    if (alignment > HEADER) panic("TrackingAllocator: over-aligned request");

    auto* header = static_cast<unsigned char*>(old_ptr) - HEADER;
    size_t old_size;
    std::memcpy(&old_size, header, sizeof(old_size));

    auto* raw = static_cast<unsigned char*>(std::realloc(header, new_size + HEADER));
    if (!raw) return nullptr;

    std::memcpy(raw, &new_size, sizeof(new_size));

    if (new_size > old_size) {
      user_bytes += new_size - old_size;
      heap_bytes += new_size - old_size;
    } else {
      user_freed += old_size - new_size;
      heap_freed += old_size - new_size;
    }

    return raw + HEADER;
  }

  void free(void* ptr) noexcept override {
    if (!ptr) return;

    auto* header = static_cast<unsigned char*>(ptr) - HEADER;
    size_t size;
    std::memcpy(&size, header, sizeof(size));

    user_freed += size;
    heap_freed += size + HEADER;

    std::free(header);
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
    return AllocType::Tracking;
  }

  size_t outstanding() const noexcept {
    return user_bytes - user_freed;
  }

  template <typename T>
  void destroy(T* ptr) {
    if (!ptr) return;

    ptr->~T();
    free(ptr);
  }

  void memReport() const noexcept {
    std::printf("Memory Usage:\n");
    std::printf("  User Allocated:  %zu bytes\n", user_bytes);
    std::printf("  User Freed:      %zu bytes\n\n", user_freed);
    std::printf("  Total Allocated: %zu bytes\n", heap_bytes);
    std::printf("  Total Freed:     %zu bytes\n", heap_freed);
  }
};
