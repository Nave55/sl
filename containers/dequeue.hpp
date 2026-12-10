#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include "vector.hpp"

template <typename T>
class Deque {
public:
  MemoryAllocator* alloc;
  Vector<T> buf;
  size_t head = 0;
  size_t tail = 0;
  size_t count = 0;

public:
  explicit Deque(MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc},
        buf{8, 8, alloc} {}

  explicit Deque(size_t initial_cap, MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc},
        buf{initial_cap == 0 ? 8 : initial_cap, initial_cap == 0 ? 8 : initial_cap, alloc} {}

  Deque(const Deque& other) noexcept
      : alloc{other.alloc},
        buf{other.buf.cap, other.buf.cap, *other.alloc},
        head{0},
        tail{other.count % other.buf.cap},
        count{other.count} {
    for (size_t i = 0; i < count; ++i) {
      buf[i] = other.buf[(other.head + i) % other.buf.cap];
    }
  }

  Deque(Deque&& other) noexcept
      : alloc{other.alloc},
        buf{std::move(other.buf)},
        head{other.head},
        tail{other.tail},
        count{other.count} {
    other.head = 0;
    other.tail = 0;
    other.count = 0;
  }

  Deque& operator=(const Deque& other) noexcept {
    if (this == &other) return *this;

    alloc = other.alloc;
    buf = Vector<T>(other.buf.cap, other.buf.cap, *alloc);
    for (size_t i = 0; i < other.count; ++i) {
      buf[i] = other.buf[(other.head + i) % other.buf.cap];
    }
    head = 0;
    tail = other.count % buf.cap;
    count = other.count;

    return *this;
  }

  Deque& operator=(Deque&& other) noexcept {
    if (this == &other) return *this;

    alloc = other.alloc;
    buf = std::move(other.buf);
    head = other.head;
    tail = other.tail;
    count = other.count;

    other.head = 0;
    other.tail = 0;
    other.count = 0;

    return *this;
  }

  ~Deque() noexcept = default;

  bool operator==(const Deque<T>& other) const noexcept {
    if (count != other.count) return false;
    for (size_t i = 0; i < count; ++i) {
      if (!(buf[(head + i) % buf.cap] == other.buf[(other.head + i) % other.buf.cap])) {
        return false;
      }
    }
    return true;
  }

  T& operator[](size_t index) noexcept {
    return buf[(head + index) % buf.cap];
  }

  const T& operator[](size_t index) const noexcept {
    return buf[(head + index) % buf.cap];
  }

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
    head = 0;
    tail = 0;
    count = 0;
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    for (size_t i = 0; i < count; ++i) {
      if (i > 0) std::printf(", ");
      printFn(buf[(head + i) % buf.cap]);
    }
    std::printf("]\n");
  }

  void printInfo() const noexcept {
    std::printf("length: %zu, capacity: %zu, head: %zu, tail: %zu\n", count, buf.cap, head, tail);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  bool pushBack(S&& val) noexcept {
    if (count == buf.cap) m_grow();
    buf[tail] = std::forward<S>(val);
    tail = (tail + 1) % buf.cap;
    ++count;
    return true;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  bool emplaceBack(Args&&... args) noexcept {
    if (count == buf.cap) m_grow();
    buf[tail] = T(std::forward<Args>(args)...);
    tail = (tail + 1) % buf.cap;
    ++count;
    return true;
  }

  std::optional<T> popBack() noexcept {
    if (count == 0) return std::nullopt;
    tail = (tail + buf.cap - 1) % buf.cap;
    T val = std::move(buf[tail]);
    --count;
    return val;
  }

  T popBackUnsafe() noexcept {
    tail = (tail + buf.cap - 1) % buf.cap;
    T val = std::move(buf[tail]);
    --count;
    return val;
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  bool pushFront(S&& val) noexcept {
    if (count == buf.cap) m_grow();
    head = (head + buf.cap - 1) % buf.cap;
    buf[head] = std::forward<S>(val);
    ++count;
    return true;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  bool emplaceFront(Args&&... args) noexcept {
    if (count == buf.cap) m_grow();
    head = (head + buf.cap - 1) % buf.cap;
    buf[head] = T(std::forward<Args>(args)...);
    ++count;
    return true;
  }

  std::optional<T> popFront() noexcept {
    if (count == 0) return std::nullopt;
    T val = std::move(buf[head]);
    head = (head + 1) % buf.cap;
    --count;
    return val;
  }

  T popFrontUnsafe() noexcept {
    T val = std::move(buf[head]);
    head = (head + 1) % buf.cap;
    --count;
    return val;
  }

  T& front() noexcept {
    return buf[head];
  }
  const T& front() const noexcept {
    return buf[head];
  }

  T& back() noexcept {
    return buf[(tail + buf.cap - 1) % buf.cap];
  }
  const T& back() const noexcept {
    return buf[(tail + buf.cap - 1) % buf.cap];
  }

private:
  void m_grow() noexcept {
    size_t old_cap = buf.cap;
    size_t new_cap = old_cap == 0 ? 8 : old_cap * 2;
    size_t old_bytes = old_cap * sizeof(T);
    size_t new_bytes = new_cap * sizeof(T);

    if (new_bytes > alloc->getChunkSize()) {
      panic("Deque capacity does not fit in a pool chunk");
    }

    if (head == 0 && alloc->canResize()) {
      T* new_ptr = static_cast<T*>(alloc->resize(buf.ptr, old_bytes, new_bytes, alignof(T)));
      if (!new_ptr) panic("Allocator resize failed");

      for (size_t i = old_cap; i < new_cap; ++i) {
        new (&new_ptr[i]) T();
      }

      buf.ptr = new_ptr;
      buf.cap = new_cap;
      buf.len = new_cap;
      tail = count;
    } else {
      T* new_ptr = static_cast<T*>(alloc->allocate(new_bytes, alignof(T)));
      if (!new_ptr) panic("Allocator resize failed");

      for (size_t i = 0; i < count; ++i) {
        new (&new_ptr[i]) T(std::move(buf.ptr[(head + i) % old_cap]));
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
      head = 0;
      tail = count;
    }
  }
};
