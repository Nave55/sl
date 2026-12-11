#pragma once

// Allocator interface + shared helpers (panic, alignment, size constants).
// Include this when you only take a MemoryAllocator&; include a concrete
// allocator header (or allocators.hpp for all of them) to create one.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

constexpr size_t DEFAULT_ALIGNMENT = 2 * sizeof(void*);
constexpr size_t BYTE = 1;
constexpr size_t KB = 1024;
constexpr size_t MB = KB * 1024ZU;
constexpr size_t GB = MB * 1024ZU;

[[noreturn]] static inline void panic(const char* msg) {
  std::fprintf(stderr, "PANIC: %s\n", msg);
  std::abort();
}

constexpr bool isPowerOfTwo(const size_t x) {
  return x != 0 && (x & (x - 1)) == 0;
}

constexpr size_t alignForwardSize(const size_t size, const size_t alignment) {
  return (size + (alignment - 1)) & ~(alignment - 1);
}

constexpr uintptr_t alignForwardUintptr(const uintptr_t p, const uintptr_t alignment) {
  return (p + (alignment - 1)) & ~(alignment - 1);
}

inline void* alignForward(void* p, size_t alignment) noexcept {
  if (!isPowerOfTwo(alignment)) panic("Alignment not power of two");
  return reinterpret_cast<void*>(alignForwardUintptr(reinterpret_cast<uintptr_t>(p), alignment));
}

enum class AllocType {
  Heap,
  Tracking,
  Arena,
  Stack,
  Pool,
  Tlsf,
  FreeList,
  Buddy,
};

// *******************************************************
//                  Allocator Interface
// *******************************************************

class MemoryAllocator {
public:
  virtual ~MemoryAllocator() = default;

  // Returns nullptr on failure (some allocators panic instead, see each one).
  virtual void* allocate(size_t bytes, size_t alignment) noexcept = 0;

  virtual void* resize(void* old_ptr, size_t old_size, size_t new_size,
                       size_t alignment) noexcept = 0;

  virtual void free(void* ptr) noexcept = 0;
  virtual bool canResize() const noexcept = 0;
  virtual bool canAlwaysFree() const noexcept = 0;
  // Largest single allocation this allocator can satisfy.
  virtual size_t getChunkSize() const noexcept = 0;
  virtual AllocType getType() const noexcept = 0;
};
