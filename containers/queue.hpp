#pragma once

#include <cstddef>
#include <optional>
#include <type_traits>
#include <utility>
#include "dequeue.hpp"

// FIFO queue. Now a thin wrapper over Deque
template <typename T>
class Queue {
public:
  Deque<T> dq;

public:
  explicit Queue(MemoryAllocator& alloc = heap_alloc) noexcept
      : dq{alloc} {}

  explicit Queue(size_t initial_cap, MemoryAllocator& alloc = heap_alloc) noexcept
      : dq{initial_cap, alloc} {}

  bool operator==(const Queue& other) const noexcept {
    return dq == other.dq;
  }

  constexpr size_t size() const noexcept {
    return dq.size();
  }
  constexpr size_t cap() const noexcept {
    return dq.cap();
  }
  constexpr bool empty() const noexcept {
    return dq.empty();
  }

  void clear() noexcept {
    dq.clear();
  }

  void reserve(size_t n) noexcept {
    dq.reserve(n);
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    dq.print(printFn);
  }

  void printInfo() const noexcept {
    dq.printInfo();
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  bool pushBack(S&& val) noexcept {
    return dq.pushBack(std::forward<S>(val));
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T& emplaceBack(Args&&... args) noexcept {
    return dq.emplaceBack(std::forward<Args>(args)...);
  }

  // Preconditions: !empty()
  T& peek() noexcept {
    return dq.front();
  }
  const T& peek() const noexcept {
    return dq.front();
  }
  T& back() noexcept {
    return dq.back();
  }
  const T& back() const noexcept {
    return dq.back();
  }

  void pop() noexcept {
    dq.dropFront();
  }

  std::optional<T> popFront() noexcept {
    return dq.popFront();
  }

  T popFrontUnsafe() noexcept {
    return dq.popFrontUnsafe();
  }

  auto begin() noexcept {
    return dq.begin();
  }
  auto end() noexcept {
    return dq.end();
  }
  auto begin() const noexcept {
    return dq.begin();
  }
  auto end() const noexcept {
    return dq.end();
  }
};
