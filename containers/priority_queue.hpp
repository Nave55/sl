#pragma once

#include <cstddef>
#include <cstdio>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>
#include "vector.hpp"

// Binary heap. With the default std::less this is a max-heap (like std::priority_queue).
template <typename T, typename Compare = std::less<T>>
class PriorityQueue {
public:
  Vector<T> buf;
  [[no_unique_address]] Compare comp{};

public:
  explicit PriorityQueue(MemoryAllocator& alloc = heap_alloc) noexcept
      : buf{size_t{8}, alloc} {}

  explicit PriorityQueue(size_t initial_cap, MemoryAllocator& alloc = heap_alloc) noexcept
      : buf{initial_cap == 0 ? 8 : initial_cap, alloc} {}

  PriorityQueue(Compare c, MemoryAllocator& alloc = heap_alloc) noexcept
      : buf{size_t{8}, alloc},
        comp{std::move(c)} {}

  PriorityQueue(const PriorityQueue&) noexcept = default;
  PriorityQueue(PriorityQueue&&) noexcept = default;
  PriorityQueue& operator=(const PriorityQueue&) noexcept = default;
  PriorityQueue& operator=(PriorityQueue&&) noexcept = default;
  ~PriorityQueue() noexcept = default;

  constexpr size_t size() const noexcept {
    return buf.len;
  }
  constexpr size_t cap() const noexcept {
    return buf.cap;
  }
  constexpr bool empty() const noexcept {
    return buf.len == 0;
  }

  void clear() noexcept {
    buf.clear();
  }

  void reserve(size_t n) noexcept {
    buf.reserve(n);
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    for (size_t i = 0; i < buf.len; ++i) {
      if (i > 0) std::printf(", ");
      printFn(buf[i]);
    }
    std::printf("]\n");
  }

  void printInfo() const noexcept {
    std::printf("length: %zu, capacity: %zu\n", buf.len, buf.cap);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  void push(S&& val) noexcept {
    buf.pushBack(std::forward<S>(val));
    m_siftUp(buf.len - 1);
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  void emplace(Args&&... args) noexcept {
    buf.emplaceBack(std::forward<Args>(args)...);
    m_siftUp(buf.len - 1);
  }

  // Precondition: !empty()
  const T& peek() const noexcept {
    return buf[0];
  }

  std::optional<T> pop() noexcept {
    if (buf.len == 0) return std::nullopt;
    return popUnsafe();
  }

  // Precondition: !empty()
  T popUnsafe() noexcept {
    T top = std::move(buf[0]);
    if (buf.len > 1) {
      buf[0] = std::move(buf[buf.len - 1]);
      buf.pop();
      m_siftDown(0);
    } else {
      buf.pop();
    }
    return top;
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
    const size_t count = buf.len;
    T val = std::move(buf[idx]);
    size_t half = count / 2;
    while (idx < half) {
      size_t child = 2 * idx + 1;
      size_t right = child + 1;
      if (right < count && comp(buf[child], buf[right])) child = right;
      if (!comp(val, buf[child])) break;
      buf[idx] = std::move(buf[child]);
      idx = child;
    }
    buf[idx] = std::move(val);
  }
};
