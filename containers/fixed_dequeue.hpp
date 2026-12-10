#pragma once

#include <concepts>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <type_traits>
#include <utility>

template <typename T, size_t N>
  requires(N > 0)
class FixedDeque {
public:
  T buf[N]{};
  size_t head = 0;
  size_t tail = 0;
  size_t count = 0;

public:
  constexpr FixedDeque() noexcept = default;

  constexpr bool operator==(const FixedDeque<T, N>& other) const noexcept {
    if (count != other.count) return false;
    for (size_t i = 0; i < count; ++i) {
      if (!(buf[(head + i) % N] == other.buf[(other.head + i) % N])) {
        return false;
      }
    }
    return true;
  }

  constexpr T& operator[](size_t index) noexcept {
    return buf[(head + index) % N];
  }

  constexpr const T& operator[](size_t index) const noexcept {
    return buf[(head + index) % N];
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

  constexpr void clear() noexcept {
    head = 0;
    tail = 0;
    count = 0;
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    for (size_t i = 0; i < count; ++i) {
      if (i > 0) std::printf(", ");
      printFn(buf[(head + i) % N]);
    }
    std::printf("]\n");
  }

  void printInfo() const noexcept {
    std::printf("length: %zu, capacity: %zu, head: %zu, tail: %zu\n", count, N, head, tail);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  constexpr bool pushBack(S&& val) noexcept {
    if (count == N) return false;
    buf[tail] = std::forward<S>(val);
    tail = (tail + 1) % N;
    ++count;
    return true;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  constexpr bool emplaceBack(Args&&... args) noexcept {
    if (count == N) return false;
    buf[tail] = T(std::forward<Args>(args)...);
    tail = (tail + 1) % N;
    ++count;
    return true;
  }

  constexpr std::optional<T> popBack() noexcept {
    if (count == 0) return std::nullopt;
    tail = (tail + N - 1) % N;
    T val = std::move(buf[tail]);
    --count;
    return val;
  }

  constexpr T popBackUnsafe() noexcept {
    tail = (tail + N - 1) % N;
    T val = std::move(buf[tail]);
    --count;
    return val;
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  constexpr bool pushFront(S&& val) noexcept {
    if (count == N) return false;
    head = (head + N - 1) % N;
    buf[head] = std::forward<S>(val);
    ++count;
    return true;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  constexpr bool emplaceFront(Args&&... args) noexcept {
    if (count == N) return false;
    head = (head + N - 1) % N;
    buf[head] = T(std::forward<Args>(args)...);
    ++count;
    return true;
  }

  constexpr std::optional<T> popFront() noexcept {
    if (count == 0) return std::nullopt;
    T val = std::move(buf[head]);
    head = (head + 1) % N;
    --count;
    return val;
  }

  constexpr T popFrontUnsafe() noexcept {
    T val = std::move(buf[head]);
    head = (head + 1) % N;
    --count;
    return val;
  }

  constexpr T& front() noexcept {
    return buf[head];
  }
  constexpr const T& front() const noexcept {
    return buf[head];
  }

  constexpr T& back() noexcept {
    return buf[(tail + N - 1) % N];
  }
  constexpr const T& back() const noexcept {
    return buf[(tail + N - 1) % N];
  }
};
