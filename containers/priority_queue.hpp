#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>
#include "vector.hpp"

template <typename T, typename Compare = std::less<T>>
class PriorityQueue {
public:
  MemoryAllocator* alloc;
  Vector<T> buf;
  size_t count = 0;
  [[no_unique_address]] Compare comp{};

public:
  explicit PriorityQueue(MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc},
        buf{8, 8, alloc} {}

  explicit PriorityQueue(size_t initial_cap, MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc},
        buf{initial_cap == 0 ? 8 : initial_cap, initial_cap == 0 ? 8 : initial_cap, alloc} {}

  PriorityQueue(const PriorityQueue& other) noexcept
      : alloc{other.alloc},
        buf{other.buf.cap, other.buf.cap, *other.alloc},
        count{other.count},
        comp{other.comp} {
    for (size_t i = 0; i < count; ++i) {
      buf[i] = other.buf[i];
    }
  }

  PriorityQueue(PriorityQueue&& other) noexcept
      : alloc{other.alloc},
        buf{std::move(other.buf)},
        count{other.count},
        comp{std::move(other.comp)} {
    other.count = 0;
  }

  PriorityQueue& operator=(const PriorityQueue& other) noexcept {
    if (this == &other) return *this;

    alloc = other.alloc;
    buf = Vector<T>(other.buf.cap, other.buf.cap, *alloc);
    for (size_t i = 0; i < other.count; ++i) {
      buf[i] = other.buf[i];
    }
    count = other.count;
    comp = other.comp;

    return *this;
  }

  PriorityQueue& operator=(PriorityQueue&& other) noexcept {
    if (this == &other) return *this;

    alloc = other.alloc;
    buf = std::move(other.buf);
    count = other.count;
    comp = std::move(other.comp);

    other.count = 0;

    return *this;
  }

  ~PriorityQueue() noexcept = default;

  constexpr size_t size() const noexcept {
    return count;
  }
  constexpr size_t cap() const noexcept {
    return buf.cap;
  }
  constexpr bool empty() const noexcept {
    return count == 0;
  }

  void clear() noexcept {
    count = 0;
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    for (size_t i = 0; i < count; ++i) {
      if (i > 0) std::printf(", ");
      printFn(buf[i]);
    }
    std::printf("]\n");
  }

  void printInfo() const noexcept {
    std::printf("length: %zu, capacity: %zu\n", count, buf.cap);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  bool push(S&& val) noexcept {
    if (count == buf.cap) m_grow();
    buf[count] = std::forward<S>(val);
    m_siftUp(count);
    ++count;
    return true;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  bool emplace(Args&&... args) noexcept {
    if (count == buf.cap) m_grow();
    buf[count] = T(std::forward<Args>(args)...);
    m_siftUp(count);
    ++count;
    return true;
  }

  const T& peek() const noexcept {
    return buf[0];
  }

  std::optional<T> pop() noexcept {
    if (count == 0) return std::nullopt;
    T top_val = std::move(buf[0]);
    --count;
    if (count > 0) {
      buf[0] = std::move(buf[count]);
      m_siftDown(0);
    }
    return top_val;
  }

  T popUnsafe() noexcept {
    T top_val = std::move(buf[0]);
    --count;
    if (count > 0) {
      buf[0] = std::move(buf[count]);
      m_siftDown(0);
    }
    return top_val;
  }

private:
  void m_siftUp(size_t idx) noexcept {
    T val = std::move(buf[idx]);
    while (idx > 0) {
      size_t parent = (idx - 1) / 2;
      if (!comp(buf[parent], val)) break;
      buf[idx] = std::move(buf[parent]);
      idx = parent;
    }
    buf[idx] = std::move(val);
  }

  void m_siftDown(size_t idx) noexcept {
    T val = std::move(buf[idx]);
    size_t half = count / 2;
    while (idx < half) {
      size_t child = 2 * idx + 1;  // Left child
      size_t right = child + 1;
      if (right < count && comp(buf[child], buf[right])) {
        child = right;  // Pick higher-priority child
      }
      if (!comp(val, buf[child])) break;
      buf[idx] = std::move(buf[child]);
      idx = child;
    }
    buf[idx] = std::move(val);
  }

  void m_grow() noexcept {
    size_t old_cap = buf.cap;
    size_t new_cap = old_cap == 0 ? 8 : old_cap * 2;
    size_t old_bytes = old_cap * sizeof(T);
    size_t new_bytes = new_cap * sizeof(T);

    if (new_bytes > alloc->getChunkSize()) {
      panic("PriorityQueue capacity does not fit in a pool chunk");
    }

    if (alloc->canResize()) {
      T* new_ptr = static_cast<T*>(alloc->resize(buf.ptr, old_bytes, new_bytes, alignof(T)));
      if (!new_ptr) panic("Allocator resize failed");

      for (size_t i = old_cap; i < new_cap; ++i) {
        new (&new_ptr[i]) T();
      }

      buf.ptr = new_ptr;
      buf.cap = new_cap;
      buf.len = new_cap;
    } else {
      T* new_ptr = static_cast<T*>(alloc->allocate(new_bytes, alignof(T)));
      if (!new_ptr) panic("Allocator resize failed");

      for (size_t i = 0; i < count; ++i) {
        new (&new_ptr[i]) T(std::move(buf.ptr[i]));
      }

      for (size_t i = count; i < new_cap; ++i) {
        new (&new_ptr[i]) T();
      }

      for (size_t i = 0; i < old_cap; ++i) {
        buf.ptr[i].~T();
      }

      if (alloc->canAlwaysFree()) alloc->free(buf.ptr);

      buf.ptr = new_ptr;
      buf.cap = new_cap;
      buf.len = new_cap;
    }
  }
};
