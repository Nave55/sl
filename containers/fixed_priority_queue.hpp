#pragma once

#include <concepts>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

template <typename T, size_t N, typename Compare = std::less<T>>
  requires(N > 0)
class FixedPriorityQueue {
public:
  T buf[N]{};
  size_t count = 0;
  [[no_unique_address]] Compare comp{};

public:
  constexpr FixedPriorityQueue() noexcept = default;

  constexpr explicit FixedPriorityQueue(Compare comp) noexcept
      : comp{std::move(comp)} {}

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
    std::printf("length: %zu, capacity: %zu\n", count, N);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  constexpr bool push(S&& val) noexcept {
    if (count == N) return false;
    buf[count] = std::forward<S>(val);
    m_siftUp(count);
    ++count;
    return true;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  constexpr bool emplace(Args&&... args) noexcept {
    if (count == N) return false;
    buf[count] = T(std::forward<Args>(args)...);
    m_siftUp(count);
    ++count;
    return true;
  }

  constexpr const T& peek() const noexcept {
    return buf[0];
  }

  constexpr std::optional<T> pop() noexcept {
    if (count == 0) return std::nullopt;
    T top_val = std::move(buf[0]);
    --count;
    if (count > 0) {
      buf[0] = std::move(buf[count]);
      m_siftDown(0);
    }
    return top_val;
  }

  constexpr T popUnsafe() noexcept {
    T top_val = std::move(buf[0]);
    --count;
    if (count > 0) {
      buf[0] = std::move(buf[count]);
      m_siftDown(0);
    }
    return top_val;
  }

private:
  constexpr void m_siftUp(size_t idx) noexcept {
    T val = std::move(buf[idx]);
    while (idx > 0) {
      size_t parent = (idx - 1) / 2;
      if (!comp(buf[parent], val)) break;
      buf[idx] = std::move(buf[parent]);
      idx = parent;
    }
    buf[idx] = std::move(val);
  }

  constexpr void m_siftDown(size_t idx) noexcept {
    T val = std::move(buf[idx]);
    size_t half = count / 2;
    while (idx < half) {
      size_t child = 2 * idx + 1;
      size_t right = child + 1;
      if (right < count && comp(buf[child], buf[right])) {
        child = right;
      }
      if (!comp(val, buf[child])) break;
      buf[idx] = std::move(buf[child]);
      idx = child;
    }
    buf[idx] = std::move(val);
  }
};
