#pragma once

#include <concepts>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <type_traits>
#include <utility>

template <typename T, size_t N>
class FixedQueue {
  static_assert(N > 0, "FixedQueue capacity N must be greater than 0");

public:
  T arr[N] = {};
  size_t head = 0;
  size_t tail = 0;
  size_t count = 0;

public:
  explicit FixedQueue() noexcept = default;

  FixedQueue(const FixedQueue& other) noexcept
      : head(0),
        tail(other.count % N),
        count(other.count) {
    for (size_t i = 0; i < count; ++i) {
      arr[i] = other.arr[(other.head + i) % N];
    }
  }

  FixedQueue(FixedQueue&& other) noexcept
      : head(0),
        tail(other.count % N),
        count(other.count) {
    for (size_t i = 0; i < count; ++i) {
      arr[i] = std::move(other.arr[(other.head + i) % N]);
    }
    other.clear();
  }

  FixedQueue& operator=(const FixedQueue& other) noexcept {
    if (this != &other) {
      for (size_t i = 0; i < other.count; ++i) {
        arr[i] = other.arr[(other.head + i) % N];
      }
      head = 0;
      tail = other.count % N;
      count = other.count;
    }
    return *this;
  }

  FixedQueue& operator=(FixedQueue&& other) noexcept {
    if (this != &other) {
      for (size_t i = 0; i < other.count; ++i) {
        arr[i] = std::move(other.arr[(other.head + i) % N]);
      }
      head = 0;
      tail = other.count % N;
      count = other.count;
      other.clear();
    }
    return *this;
  }

  ~FixedQueue() noexcept = default;

  bool operator==(const FixedQueue<T, N>& other) const noexcept {
    if (count != other.count) return false;
    for (size_t i = 0; i < count; ++i) {
      if (!(arr[(head + i) % N] == other.arr[(other.head + i) % N])) {
        return false;
      }
    }
    return true;
  }

  constexpr size_t size() const noexcept {
    return count;
  }

  constexpr size_t cap() const noexcept {
    return N;
  }

  constexpr bool empty() const noexcept {
    return count == 0;
  }

  constexpr bool full() const noexcept {
    return count == N;
  }

  void clear() noexcept {
    head = 0;
    tail = 0;
    count = 0;
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    for (size_t i = 0; i < count; ++i) {
      if (i > 0) std::printf(", ");
      printFn(arr[(head + i) % N]);
    }
    std::printf("]\n");
  }

  void printInfo() const noexcept {
    std::printf("length: %zu, capacity: %zu, head: %zu, tail: %zu\n", count, N, head, tail);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  bool pushBack(S&& val) noexcept {
    if (count >= N) return false;
    arr[tail] = std::forward<S>(val);
    tail = (tail + 1) % N;
    ++count;
    return true;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  bool emplaceBack(Args&&... args) noexcept {
    if (count >= N) return false;
    arr[tail] = T(std::forward<Args>(args)...);
    tail = (tail + 1) % N;
    ++count;
    return true;
  }

  T& back() noexcept {
    return arr[(tail + N - 1) % N];
  }

  const T& back() const noexcept {
    return arr[(tail + N - 1) % N];
  }

  T& peek() noexcept {
    return arr[head];
  }
  const T& peek() const noexcept {
    return arr[head];
  }

  void pop() noexcept {
    if (count == 0) return;
    head = (head + 1) % N;
    --count;
  }

  std::optional<T> popFront() noexcept {
    if (count == 0) return std::nullopt;
    T val = std::move(arr[head]);
    head = (head + 1) % N;
    --count;
    return val;
  }

  T popFrontUnsafe() noexcept {
    T val = std::move(arr[head]);
    head = (head + 1) % N;
    --count;
    return val;
  }
};
