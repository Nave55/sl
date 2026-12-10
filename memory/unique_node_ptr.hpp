#pragma once

#include <concepts>
#include <utility>
#include "allocators.hpp"

template <typename T, typename... Args>
  requires std::constructible_from<T, Args...>
T* createNode(MemoryAllocator& alloc, Args&&... args) noexcept {
  if (sizeof(T) > alloc.getChunkSize()) {
    panic("Node size does not fit in a pool chunk");
  }
  void* mem = alloc.allocate(sizeof(T), alignof(T));
  if (!mem) panic("Allocator failed to allocate node");
  return new (mem) T(std::forward<Args>(args)...);
}

template <typename T>
void destroyNode(MemoryAllocator& alloc, T* node) noexcept {
  if (!node) return;
  node->~T();
  if (alloc.canAlwaysFree()) {
    alloc.free(node);
  }
}

template <typename T>
class UniqueNodePtr {
public:
  T* ptr = nullptr;
  MemoryAllocator* alloc = nullptr;

  UniqueNodePtr() noexcept = default;
  UniqueNodePtr(T* ptr, MemoryAllocator* alloc) noexcept
      : ptr{ptr},
        alloc{alloc} {}

  UniqueNodePtr(const UniqueNodePtr&) = delete;
  UniqueNodePtr& operator=(const UniqueNodePtr&) = delete;

  UniqueNodePtr(UniqueNodePtr&& other) noexcept
      : ptr{other.ptr},
        alloc{other.alloc} {
    other.ptr = nullptr;
    other.alloc = nullptr;
  }

  UniqueNodePtr& operator=(UniqueNodePtr&& other) noexcept {
    if (this == &other) return *this;
    reset();
    ptr = other.ptr;
    alloc = other.alloc;
    other.ptr = nullptr;
    other.alloc = nullptr;
    return *this;
  }

  ~UniqueNodePtr() noexcept {
    reset();
  }

  void reset() noexcept {
    if (ptr && alloc) {
      destroyNode(*alloc, ptr);
    }
    ptr = nullptr;
    alloc = nullptr;
  }

  // Detach ownership without freeing (useful for moving a node to another intrusive container)
  T* release() noexcept {
    T* raw = ptr;
    ptr = nullptr;
    alloc = nullptr;
    return raw;
  }

  T* get() const noexcept {
    return ptr;
  }
  T* operator->() const noexcept {
    return ptr;
  }
  T& operator*() const noexcept {
    return *ptr;
  }
  explicit operator bool() const noexcept {
    return ptr != nullptr;
  }
};
