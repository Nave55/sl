#pragma once

#include <bit>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include "../memory/heap_allocator.hpp"

// Growable ring-buffer deque.
template <typename T>
class Deque {
public:
  MemoryAllocator* alloc;

private:
  T* m_ptr = nullptr;
  size_t m_cap = 0;  // 0 or a power of two
  size_t m_head = 0;
  size_t m_count = 0;

public:
  // No allocation until the first push.
  explicit Deque(MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc} {}

  explicit Deque(size_t initial_cap, MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc} {
    reserve(initial_cap);
  }

  Deque(const Deque& other) noexcept
      : alloc{other.alloc} {
    reserve(other.m_count);
    for (size_t i = 0; i < other.m_count; ++i) std::construct_at(m_ptr + i, other[i]);
    m_count = other.m_count;
  }

  Deque(Deque&& other) noexcept
      : alloc{other.alloc},
        m_ptr{std::exchange(other.m_ptr, nullptr)},
        m_cap{std::exchange(other.m_cap, 0)},
        m_head{std::exchange(other.m_head, 0)},
        m_count{std::exchange(other.m_count, 0)} {}

  Deque& operator=(const Deque& other) noexcept {
    if (this == &other) return *this;
    Deque copy(other);
    return *this = std::move(copy);
  }

  Deque& operator=(Deque&& other) noexcept {
    if (this == &other) return *this;
    clear();
    m_release();
    alloc = other.alloc;
    m_ptr = std::exchange(other.m_ptr, nullptr);
    m_cap = std::exchange(other.m_cap, 0);
    m_head = std::exchange(other.m_head, 0);
    m_count = std::exchange(other.m_count, 0);
    return *this;
  }

  ~Deque() noexcept {
    clear();
    m_release();
  }

  bool operator==(const Deque& other) const noexcept {
    if (m_count != other.m_count) return false;
    for (size_t i = 0; i < m_count; ++i)
      if (!((*this)[i] == other[i])) return false;
    return true;
  }

  // Index 0 is the front.
  T& operator[](size_t index) noexcept {
    return m_ptr[m_slot(index)];
  }
  const T& operator[](size_t index) const noexcept {
    return m_ptr[m_slot(index)];
  }

  std::optional<T&> at(size_t index) noexcept {
    if (index >= m_count) return std::nullopt;
    return (*this)[index];
  }
  std::optional<const T&> at(size_t index) const noexcept {
    if (index >= m_count) return std::nullopt;
    return (*this)[index];
  }

  constexpr size_t size() const noexcept {
    return m_count;
  }
  constexpr size_t cap() const noexcept {
    return m_cap;
  }
  constexpr bool empty() const noexcept {
    return m_count == 0;
  }

  // Destroys the elements (the old clear() left them alive in the buffer).
  void clear() noexcept {
    if constexpr (!std::is_trivially_destructible_v<T>) {
      for (size_t i = 0; i < m_count; ++i) std::destroy_at(&(*this)[i]);
    }
    m_head = 0;
    m_count = 0;
  }

  void reserve(size_t n) noexcept {
    if (n > m_cap) m_regrow(n);
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    for (size_t i = 0; i < m_count; ++i) {
      if (i > 0) std::printf(", ");
      printFn((*this)[i]);
    }
    std::printf("]\n");
  }

  void printInfo() const noexcept {
    std::printf("length: %zu, capacity: %zu, head: %zu\n", m_count, m_cap, m_head);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  bool pushBack(S&& val) noexcept {
    emplaceBack(std::forward<S>(val));
    return true;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T& emplaceBack(Args&&... args) noexcept {
    if (m_count == m_cap) {
      T tmp(std::forward<Args>(args)...);  // args may alias an element
      m_regrow(m_cap + 1);
      return *std::construct_at(&m_ptr[m_slot(m_count++)], std::move(tmp));
    }
    return *std::construct_at(&m_ptr[m_slot(m_count++)], std::forward<Args>(args)...);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  bool pushFront(S&& val) noexcept {
    emplaceFront(std::forward<S>(val));
    return true;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T& emplaceFront(Args&&... args) noexcept {
    if (m_count == m_cap) {
      T tmp(std::forward<Args>(args)...);
      m_regrow(m_cap + 1);
      m_head = (m_head - 1) & (m_cap - 1);
      ++m_count;
      return *std::construct_at(&m_ptr[m_head], std::move(tmp));
    }
    m_head = (m_head - 1) & (m_cap - 1);
    ++m_count;
    return *std::construct_at(&m_ptr[m_head], std::forward<Args>(args)...);
  }

  std::optional<T> popBack() noexcept {
    if (m_count == 0) return std::nullopt;
    return popBackUnsafe();
  }

  // Precondition: !empty()
  T popBackUnsafe() noexcept {
    T* slot = &(*this)[m_count - 1];
    T val = std::move(*slot);
    std::destroy_at(slot);
    --m_count;
    return val;
  }

  std::optional<T> popFront() noexcept {
    if (m_count == 0) return std::nullopt;
    return popFrontUnsafe();
  }

  // Precondition: !empty()
  T popFrontUnsafe() noexcept {
    T* slot = &m_ptr[m_head];
    T val = std::move(*slot);
    std::destroy_at(slot);
    m_head = (m_head + 1) & (m_cap - 1);
    --m_count;
    return val;
  }

  // Drop the front element without returning it.
  void dropFront() noexcept {
    if (m_count == 0) return;
    std::destroy_at(&m_ptr[m_head]);
    m_head = (m_head + 1) & (m_cap - 1);
    --m_count;
  }

  void dropBack() noexcept {
    if (m_count == 0) return;
    std::destroy_at(&(*this)[--m_count]);
  }

  // Preconditions: !empty()
  T& front() noexcept {
    return m_ptr[m_head];
  }
  const T& front() const noexcept {
    return m_ptr[m_head];
  }
  T& back() noexcept {
    return (*this)[m_count - 1];
  }
  const T& back() const noexcept {
    return (*this)[m_count - 1];
  }

  // Range-for support (front to back).
  template <bool IsConst>
  struct Iter {
    using DequePtr = std::conditional_t<IsConst, const Deque*, Deque*>;
    DequePtr dq;
    size_t i;
    decltype(auto) operator*() const noexcept {
      return (*dq)[i];
    }
    Iter& operator++() noexcept {
      ++i;
      return *this;
    }
    bool operator==(const Iter&) const noexcept = default;
  };
  Iter<false> begin() noexcept {
    return {this, 0};
  }
  Iter<false> end() noexcept {
    return {this, m_count};
  }
  Iter<true> begin() const noexcept {
    return {this, 0};
  }
  Iter<true> end() const noexcept {
    return {this, m_count};
  }

private:
  size_t m_slot(size_t index) const noexcept {
    return (m_head + index) & (m_cap - 1);
  }

  void m_release() noexcept {
    if (m_ptr && alloc->canAlwaysFree()) alloc->free(m_ptr);
    m_ptr = nullptr;
    m_cap = 0;
  }

  // Reallocate to a power of two >= max(min_cap, 8), unwrapping to head = 0.
  void m_regrow(size_t min_cap) noexcept {
    size_t new_cap = std::bit_ceil(min_cap < 8 ? size_t{8} : min_cap);
    if (new_cap < m_cap * 2) new_cap = m_cap * 2;
    if (new_cap > SIZE_MAX / sizeof(T) || new_cap * sizeof(T) > alloc->getChunkSize())
      panic("Deque capacity does not fit in the allocator's chunk size");

    T* np = static_cast<T*>(alloc->allocate(new_cap * sizeof(T), alignof(T)));
    if (!np) panic("Deque: allocation failed");

    for (size_t i = 0; i < m_count; ++i) {
      T* old = &m_ptr[m_slot(i)];
      std::construct_at(np + i, std::move(*old));
      std::destroy_at(old);
    }
    m_release();
    m_ptr = np;
    m_cap = new_cap;
    m_head = 0;
  }
};
