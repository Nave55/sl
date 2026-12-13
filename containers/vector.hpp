#pragma once

#include <algorithm>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include "../memory/heap_allocator.hpp"
#include "../tools/concepts.hpp"

template <typename T>
class Vector {
private:
  MemoryAllocator* m_alloc;

public:
  size_t len = 0;
  size_t cap = 0;
  T* ptr = nullptr;

public:
  explicit Vector(MemoryAllocator& alloc = heap_alloc) noexcept
      : Vector(size_t{8}, alloc) {}

  explicit Vector(size_t cap, MemoryAllocator& alloc = heap_alloc) noexcept
      : m_alloc{&alloc},
        len{0},
        cap{cap},
        ptr{m_allocate(cap)} {}

  explicit Vector(size_t sz, size_t cap, MemoryAllocator& alloc = heap_alloc) noexcept
      : m_alloc{&alloc},
        len{0},
        cap{std::max(sz, cap)},
        ptr{m_allocate(std::max(sz, cap))} {
    for (; len < sz; ++len) std::construct_at(&ptr[len]);
  }

  explicit Vector(std::initializer_list<T> lst, MemoryAllocator& alloc = heap_alloc) noexcept
      : Vector(lst, lst.size(), alloc) {}

  explicit Vector(std::initializer_list<T> lst, size_t cap,
                  MemoryAllocator& alloc = heap_alloc) noexcept
      : m_alloc{&alloc},
        len{0},
        cap{std::max(cap, lst.size())},
        ptr{m_allocate(std::max(cap, lst.size()))} {
    for (const T& v : lst) std::construct_at(&ptr[len++], v);
  }

  ~Vector() noexcept {
    m_destroyRange(0, len);
    m_release(ptr);
  }

  Vector(const Vector& vec) noexcept
      : m_alloc{vec.m_alloc},
        len{0},
        cap{vec.cap},
        ptr{m_allocate(vec.cap)} {
    for (; len < vec.len; ++len) std::construct_at(&ptr[len], vec.ptr[len]);
  }

  // Moved-from vector keeps its allocator and is empty but usable.
  Vector(Vector&& vec) noexcept
      : m_alloc{vec.m_alloc},
        len{std::exchange(vec.len, 0)},
        cap{std::exchange(vec.cap, 0)},
        ptr{std::exchange(vec.ptr, nullptr)} {}

  Vector& operator=(const Vector& other) noexcept {
    if (this == &other) return *this;
    Vector copy(other);
    return *this = std::move(copy);
  }

  Vector& operator=(Vector&& other) noexcept {
    if (this == &other) return *this;

    m_destroyRange(0, len);
    m_release(ptr);

    m_alloc = other.m_alloc;
    ptr = std::exchange(other.ptr, nullptr);
    len = std::exchange(other.len, 0);
    cap = std::exchange(other.cap, 0);

    return *this;
  }

  bool operator==(const Vector& other) const {
    if (len != other.len) return false;
    for (size_t i = 0; i < len; ++i) {
      if (!(ptr[i] == other.ptr[i])) return false;
    }
    return true;
  }

  Vector& operator+=(const T& scalar)
    requires Concept::Numeric<T>
  {
    for (auto& val : *this) val += scalar;
    return *this;
  }

  Vector& operator-=(const T& scalar)
    requires Concept::Numeric<T>
  {
    for (auto& val : *this) val -= scalar;
    return *this;
  }

  Vector& operator*=(const T& scalar)
    requires Concept::Numeric<T>
  {
    for (auto& val : *this) val *= scalar;
    return *this;
  }

  Vector& operator/=(const T& scalar)
    requires Concept::Numeric<T>
  {
    for (auto& val : *this) val /= scalar;
    return *this;
  }

  T& operator[](size_t i) noexcept {
    return ptr[i];
  }

  const T& operator[](size_t i) const noexcept {
    return ptr[i];
  }

  std::optional<T&> at(size_t i) noexcept {
    if (i >= len) return std::nullopt;
    return ptr[i];
  }

  std::optional<const T&> at(size_t i) const noexcept {
    if (i >= len) return std::nullopt;
    return ptr[i];
  }

  size_t size() const noexcept {
    return len;
  }

  T* begin() const noexcept {
    return ptr;
  }

  T* end() const noexcept {
    return ptr + len;
  }

  std::span<T> slice(size_t start, size_t end) noexcept {
    if (start >= end) return {};
    size_t actual_end = std::min(len, end);
    return std::span<T>(begin() + start, begin() + actual_end);
  }

  std::span<T> toSpan() noexcept {
    return std::span<T>(ptr, len);
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    for (size_t i = 0; i < len; ++i) {
      if (i > 0) std::printf(", ");
      printFn(ptr[i]);
    }
    std::printf("]\n");
  }

  void printInfo() const noexcept {
    std::printf("length: ");
    std::printf("%zu", len);
    std::printf(", capacity: ");
    std::printf("%zu\n", cap);
  }

  T first() const noexcept {
    return ptr[0];
  }

  T last() const noexcept {
    return ptr[len - 1];
  }

  void clear() noexcept {
    m_destroyRange(0, len);
    len = 0;
  }

  void fill(const T& val) noexcept {
    std::fill(begin(), end(), val);
  }

  void reverse() noexcept {
    for (size_t i = 0; i < len / 2; ++i) std::swap(ptr[i], ptr[len - 1 - i]);
  }

  void sort() noexcept {
    std::sort(begin(), end());
  }

  void sortDescending() noexcept {
    std::sort(begin(), end(), [](const T& a, const T& b) { return a > b; });
  }

  template <typename Fn>
  void sortBy(Fn fn) noexcept {
    std::sort(begin(), end(), fn);
  }

  std::optional<size_t> linearSearch(const T& x) const noexcept {
    for (size_t i = 0; i < len; i++) {
      if (ptr[i] == x) return i;
    }

    return std::nullopt;
  }

  std::optional<size_t> binarySearch(const T& x) const noexcept {
    return binarySearch(x, [](const T& a, const T& b) { return a < b; });
  }

  // Half-open [low, high) so no signed/unsigned underflow tricks are needed.
  template <typename Compare>
  std::optional<size_t> binarySearch(const T& x, Compare cmp) const noexcept {
    size_t low = 0, high = len;
    while (low < high) {
      size_t mid = low + (high - low) / 2;
      if (cmp(ptr[mid], x)) {
        low = mid + 1;
      } else if (cmp(x, ptr[mid])) {
        high = mid;
      } else {
        return mid;
      }
    }
    return std::nullopt;
  }

  size_t countValues(const T& x) const noexcept {
    size_t ttl = 0;
    for (size_t i = 0; i < len; i++) {
      if (ptr[i] == x) ttl++;
    }

    return ttl;
  }

  // Grow to new_size, filling new slots with copies of val (does not shrink).
  void extend(size_t new_size, const T& val = T()) noexcept {
    if (new_size > cap) m_resizeCapacity(new_size);
    for (; len < new_size; ++len) std::construct_at(&ptr[len], val);
  }

  // Grow or shrink to exactly new_size.
  void resize(size_t new_size, const T& val = T()) noexcept {
    if (new_size < len) {
      m_destroyRange(new_size, len);
      len = new_size;
    } else {
      extend(new_size, val);
    }
  }

  void reserve(size_t new_cap) noexcept {
    if (new_cap > cap) m_resizeCapacity(new_cap);
  }

  // Reduce capacity to new_size (never below len).
  void shrink(size_t new_size) noexcept {
    new_size = std::max(new_size, len);
    if (new_size < cap) m_resizeCapacity(new_size);
  }

  void shrinkToFit() noexcept {
    if (len < cap) m_resizeCapacity(len);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  void pushBack(S&& val) noexcept {
    if (len == cap) {
      // val may alias an element of this vector: copy it out before reallocating
      T tmp(std::forward<S>(val));
      m_grow();
      std::construct_at(&ptr[len++], std::move(tmp));
      return;
    }
    std::construct_at(&ptr[len++], std::forward<S>(val));
  }

  // Constructs in place from any constructor arguments (was limited to a single T).
  template <typename... Args>
    requires std::constructible_from<T, Args&&...>
  T& emplaceBack(Args&&... args) noexcept {
    if (len == cap) m_grow();
    return *std::construct_at(&ptr[len++], std::forward<Args>(args)...);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  void insert(S&& val, size_t ind) noexcept {
    if (ind > len) ind = len;
    T tmp(std::forward<S>(val));
    if (len == cap) m_grow();

    if (ind == len) {
      std::construct_at(&ptr[len++], std::move(tmp));
      return;
    }
    std::construct_at(&ptr[len], std::move(ptr[len - 1]));
    for (size_t i = len - 1; i > ind; --i) ptr[i] = std::move(ptr[i - 1]);
    ptr[ind] = std::move(tmp);
    ++len;
  }

  void pop() noexcept {
    if (len > 0) std::destroy_at(&ptr[--len]);
  }

  std::optional<T> popBack() noexcept {
    if (len == 0) return std::nullopt;
    T v = std::move(ptr[--len]);
    std::destroy_at(&ptr[len]);
    return v;
  }

  T popBackUnsafe() noexcept {
    T v = std::move(ptr[--len]);
    std::destroy_at(&ptr[len]);
    return v;
  }

  void orderedRemove(size_t ind) noexcept {
    if (ind >= len) return;
    for (size_t i = ind; i + 1 < len; ++i) ptr[i] = std::move(ptr[i + 1]);
    std::destroy_at(&ptr[--len]);
  }

  void unorderedRemove(size_t ind) noexcept {
    if (ind >= len) return;
    if (ind != len - 1) ptr[ind] = std::move(ptr[len - 1]);
    std::destroy_at(&ptr[--len]);
  }

  // Removes every element equal to val, keeping order. O(n).
  void deleteVal(const T& val) noexcept {
    size_t w = 0;
    for (size_t r = 0; r < len; ++r) {
      if (!(ptr[r] == val)) {
        if (w != r) ptr[w] = std::move(ptr[r]);
        ++w;
      }
    }
    m_destroyRange(w, len);
    len = w;
  }

  void deleteValUnordered(const T& val) noexcept {
    for (size_t i = len; i-- > 0;)
      if (ptr[i] == val) unorderedRemove(i);
  }

  template <typename Fn>
  Vector& mapIter(Fn fn) noexcept {
    for (size_t i = 0; i < len; ++i) fn(ptr[i]);
    return *this;
  }

  template <typename Out, typename Fn>
  size_t filter(Out& out, Fn fn) {
    size_t count = 0;
    for (size_t i = 0; i < len; ++i) {
      if (fn(ptr[i])) {
        if constexpr (requires { out.emplaceBack(ptr[i]); }) {
          out.emplaceBack(ptr[i]);
        } else {
          out[count++] = ptr[i];
        }
      }
    }
    return count;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> sum() const noexcept {
    if (len == 0) return std::nullopt;
    if (len == 1) return static_cast<Rtype>(ptr[0]);
    Rtype ttl = 0;
    for (size_t i = 0; i < len; ++i) ttl += static_cast<Rtype>(ptr[i]);
    return ttl;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> sum(size_t start, size_t end) const noexcept {
    if (len == 0 || start > len || end > len || start > end) return std::nullopt;
    Rtype ttl = 0;
    for (size_t i = start; i < end; ++i) ttl += static_cast<Rtype>(ptr[i]);
    return ttl;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> product() const noexcept {
    if (len == 0) return std::nullopt;
    if (len == 1) return static_cast<Rtype>(ptr[0]);
    Rtype ttl = 1;
    for (size_t i = 0; i < len; ++i) ttl *= static_cast<Rtype>(ptr[i]);
    return ttl;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> product(size_t start, size_t end) const noexcept {
    if (len == 0 || start > len || end > len || start > end) return std::nullopt;
    Rtype ttl = 1;
    for (size_t i = start; i < end; ++i) ttl *= static_cast<Rtype>(ptr[i]);
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> foldl(Rtype init, Fn fn) const noexcept {
    if (len == 0) return std::nullopt;
    Rtype ttl = init;
    for (size_t i = 0; i < len; ++i) fn(ttl, ptr[i]);
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> foldl(size_t start, size_t end, Rtype init, Fn fn) const noexcept {
    if (len == 0 || start > len || end > len || start > end) return std::nullopt;
    Rtype ttl = init;
    for (size_t i = start; i < end; ++i) fn(ttl, ptr[i]);
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> reduce(Fn fn) const noexcept {
    if (len == 0) return std::nullopt;
    if (len == 1) return static_cast<Rtype>(ptr[0]);
    Rtype ttl = static_cast<Rtype>(ptr[0]);
    for (size_t i = 1; i < len; ++i) fn(ttl, static_cast<Rtype>(ptr[i]));
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> reduce(size_t start, size_t end, Fn fn) const noexcept {
    if (len == 0 || start >= end || end > len) return std::nullopt;
    Rtype ttl = static_cast<Rtype>(ptr[start]);
    for (size_t i = start + 1; i < end; ++i) fn(ttl, static_cast<Rtype>(ptr[i]));
    return ttl;
  }

private:
  T* m_allocate(size_t n) noexcept {
    if (n == 0) return nullptr;
    if (n > SIZE_MAX / sizeof(T) || sizeof(T) * n > m_alloc->getChunkSize())
      panic("Vector capacity does not fit in the allocator's chunk size");
    T* p = static_cast<T*>(m_alloc->allocate(sizeof(T) * n, alignof(T)));
    if (!p) panic("Vector: allocation failed");
    return p;
  }

  void m_release(T* p) noexcept {
    if (p && m_alloc->canAlwaysFree()) m_alloc->free(p);
  }

  void m_destroyRange(size_t from, size_t to) noexcept {
    if constexpr (!std::is_trivially_destructible_v<T>) {
      for (size_t i = from; i < to; ++i) std::destroy_at(&ptr[i]);
    }
  }

  // cap*2 used to stay 0 forever for a moved-from / zero-capacity vector.
  void m_grow() noexcept {
    m_resizeCapacity(cap < 4 ? 8 : cap * 2);
  }

  void m_resizeCapacity(size_t new_cap) noexcept {
    if (new_cap < len) panic("Vector resize below length");
    if (new_cap == cap) return;

    // allocator->resize may memcpy the bytes (realloc), which is only valid
    // for trivially copyable types; everything else is moved element-wise.
    if (m_alloc->canResize() && std::is_trivially_copyable_v<T> && ptr) {
      if (new_cap > SIZE_MAX / sizeof(T) || sizeof(T) * new_cap > m_alloc->getChunkSize())
        panic("Vector capacity does not fit in the allocator's chunk size");
      T* new_vec =
          static_cast<T*>(m_alloc->resize(ptr, cap * sizeof(T), new_cap * sizeof(T), alignof(T)));
      if (!new_vec && new_cap != 0) panic("Allocator resize failed");
      ptr = new_vec;
      cap = new_cap;
      return;
    }

    T* new_vec = m_allocate(new_cap);
    for (size_t i = 0; i < len; ++i) std::construct_at(&new_vec[i], std::move(ptr[i]));
    m_destroyRange(0, len);
    m_release(ptr);  // was an unconditional free (panics on Arena/Stack)
    ptr = new_vec;
    cap = new_cap;
  }
};
