#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <initializer_list>
#include <type_traits>
#include <utility>
#include <optional>
#include <span>
#include "../tools/concepts.hpp"

template <typename T, size_t N>
struct FixedVector {
  T arr[N] = {};
  size_t len = 0;

  explicit FixedVector() noexcept = default;

  explicit FixedVector(std::initializer_list<T> lst) noexcept {
    size_t count = (N < lst.size()) ? N : lst.size();
    auto it = lst.begin();
    for (size_t i = 0; i < count; ++i) {
      arr[i] = *it++;
    }
    len = count;
  }

  FixedVector(const FixedVector& other) noexcept
      : len(other.len) {
    for (size_t i = 0; i < other.len; ++i) {
      arr[i] = other.arr[i];
    }
  }

  FixedVector(FixedVector&& other) noexcept
      : len(other.len) {
    for (size_t i = 0; i < other.len; ++i) {
      arr[i] = std::move(other.arr[i]);
    }
    other.len = 0;
  }

  FixedVector& operator=(const FixedVector& other) noexcept {
    if (this != &other) {
      for (size_t i = 0; i < other.len; ++i) {
        arr[i] = other.arr[i];
      }
      len = other.len;
    }
    return *this;
  }

  FixedVector& operator=(FixedVector&& other) noexcept {
    if (this != &other) {
      for (size_t i = 0; i < other.len; ++i) {
        arr[i] = std::move(other.arr[i]);
      }
      len = other.len;
      other.len = 0;
    }
    return *this;
  }

  ~FixedVector() noexcept = default;

  bool operator==(const FixedVector<T, N>& other) const {
    if (len != other.len) return false;  // used to compare only this->len elements
    for (size_t i = 0; i < len; ++i) {
      if (!(arr[i] == other.arr[i])) return false;
    }
    return true;
  }

  FixedVector& operator+=(const T& scalar)
    requires Concept::Numeric<T>
  {
    for (auto& val : *this) val += scalar;
    return *this;
  }

  FixedVector& operator-=(const T& scalar)
    requires Concept::Numeric<T>
  {
    for (auto& val : *this) val -= scalar;
    return *this;
  }

  FixedVector& operator*=(const T& scalar)
    requires Concept::Numeric<T>
  {
    for (auto& val : *this) val *= scalar;
    return *this;
  }

  FixedVector& operator/=(const T& scalar)
    requires Concept::Numeric<T>
  {
    for (auto& val : *this) val /= scalar;
    return *this;
  }

  T& operator[](size_t i) noexcept {
    return arr[i];
  }

  const T& operator[](size_t i) const noexcept {
    return arr[i];
  }

  std::optional<T&> at(size_t i) noexcept {
    if (i >= len) return std::nullopt;
    return arr[i];
  }

  std::optional<const T&> at(size_t i) const noexcept {
    if (i >= len) return std::nullopt;
    return arr[i];
  }

  constexpr size_t size() const noexcept {
    return len;
  }

  constexpr size_t cap() const noexcept {
    return N;
  }

  T* begin() noexcept {
    return &arr[0];
  }

  const T* begin() const noexcept {
    return &arr[0];
  }

  std::span<T> slice(size_t start, size_t end) noexcept {
    if (start >= end) return {};
    size_t actual_end = std::min(len, end);
    return std::span<T>(begin() + start, begin() + actual_end);
  }

  std::span<T> toSpan() noexcept {
    return std::span<T>(&arr[0], len);
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    for (size_t i = 0; i < len; ++i) {
      if (i > 0) std::printf(", ");
      printFn(arr[i]);
    }
    std::printf("]\n");
  }

  void printInfo() const noexcept {
    std::printf("length: ");
    std::printf("%zu", len);
    std::printf(", capacity: ");
    std::printf("%zu\n", N);
  }

  // arr + len, not &arr[len]: subscripting one-past-the-end is UB when len == N.
  T* end() noexcept {
    return arr + len;
  }

  const T* end() const noexcept {
    return arr + len;
  }

  constexpr bool full() const noexcept {
    return len == N;
  }

  T first() const noexcept {
    return arr[0];
  }

  T last() const noexcept {
    return arr[len - 1];
  }

  void clear() noexcept {
    len = 0;
  }

  void fill(const T& val) noexcept {
    std::fill(begin(), end(), val);
  }

  void reverse() noexcept {
    for (size_t i = 0; i < len / 2; ++i) std::swap(arr[i], arr[len - 1 - i]);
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
      if (arr[i] == x) return i;
    }

    return std::nullopt;
  }

  std::optional<size_t> binarySearch(const T& x) const noexcept {
    return binarySearch(x, [](const T& a, const T& b) { return a < b; });
  }

  // Searches [0, len). The old version searched [0, N), i.e. including
  // uninitialized/stale slots past the end, and missed real elements.
  template <typename Compare>
  std::optional<size_t> binarySearch(const T& x, Compare cmp) const noexcept {
    size_t low = 0, high = len;
    while (low < high) {
      size_t mid = low + (high - low) / 2;
      if (cmp(arr[mid], x)) {
        low = mid + 1;
      } else if (cmp(x, arr[mid])) {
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
      if (arr[i] == x) ttl++;
    }

    return ttl;
  }

  void extend(size_t new_size, const T& val = T()) noexcept {
    size_t min_size = std::min(N, new_size);
    for (size_t i = len; i < min_size; ++i) arr[i] = val;
    len = min_size;
  }

  // Set the length (clamped to N). New slots keep whatever they held.
  void resize(size_t new_size) noexcept {
    len = std::min(N, new_size);
  }

  // This never reserved anything; it changed len. Kept for compatibility.
  [[deprecated("FixedVector::reserve sets the length; use resize()")]]
  void reserve(size_t new_size) noexcept {
    resize(new_size);
  }

  // Return false when full (was silently dropped).
  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  bool pushBack(S&& val) noexcept {
    if (len >= N) return false;
    arr[len++] = std::forward<S>(val);
    return true;
  }

  // The slot already holds a live T, so assign rather than placement-new over
  // it (which leaked the old object's resources). Accepts any ctor args now.
  template <typename... Args>
    requires std::constructible_from<T, Args&&...>
  bool emplaceBack(Args&&... args) noexcept {
    if (len >= N) return false;
    arr[len++] = T(std::forward<Args>(args)...);
    return true;
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, T>
  bool insert(S&& val, size_t ind) noexcept {
    if (len >= N) return false;
    if (ind > len) ind = len;
    for (size_t i = len; i > ind; --i) arr[i] = std::move(arr[i - 1]);

    arr[ind] = std::forward<S>(val);
    ++len;
    return true;
  }

  void pop() noexcept {
    if (len != 0) len--;
  }

  std::optional<T> popBack() noexcept {
    if (len == 0) return std::nullopt;
    return std::move(arr[--len]);
  }

  T popBackUnsafe() noexcept {
    return std::move(arr[--len]);
  }
  void orderedRemove(size_t ind) noexcept {
    if (ind >= len) return;
    for (size_t i = ind; i + 1 < len; ++i) arr[i] = std::move(arr[i + 1]);
    --len;
  }

  void unorderedRemove(size_t ind) noexcept {
    if (ind >= len) return;
    --len;
    if (ind != len) arr[ind] = std::move(arr[len]);  // avoid self-move-assign
  }

  // O(n) single pass (was O(n^2)).
  void deleteVal(const T& val) noexcept {
    size_t w = 0;
    for (size_t r = 0; r < len; ++r) {
      if (!(arr[r] == val)) {
        if (w != r) arr[w] = std::move(arr[r]);
        ++w;
      }
    }
    len = w;
  }

  void deleteValUnordered(const T& val) noexcept {
    for (size_t i = len; i-- > 0;)
      if (arr[i] == val) unorderedRemove(i);
  }

  template <typename Fn>
  void mapIter(Fn fn) noexcept {
    for (size_t i = 0; i < len; ++i) fn(arr[i]);
  }

  template <typename Out, typename Fn>
  size_t filter(Out& out, Fn fn) {
    size_t count = 0;
    for (size_t i = 0; i < len; ++i) {
      if (fn(arr[i])) {
        if constexpr (requires { out.emplaceBack(arr[i]); }) {
          out.emplaceBack(arr[i]);
        } else {
          out[count++] = arr[i];
        }
      }
    }
    return count;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> sum() const noexcept {
    if (len == 0) return std::nullopt;
    if (len == 1) return static_cast<Rtype>(arr[0]);
    Rtype ttl = 0;
    for (size_t i = 0; i < len; ++i) ttl += static_cast<Rtype>(arr[i]);
    return ttl;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> sum(size_t start, size_t end) const noexcept {
    if (len == 0 || start > len || end > len || start > end) return std::nullopt;
    Rtype ttl = 0;
    for (size_t i = start; i < end; ++i) ttl += static_cast<Rtype>(arr[i]);
    return ttl;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> product() const noexcept {
    if (len == 0) return std::nullopt;
    if (len == 1) return static_cast<Rtype>(arr[0]);
    Rtype ttl = 1;
    for (size_t i = 0; i < len; ++i) ttl *= static_cast<Rtype>(arr[i]);
    return ttl;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> product(size_t start, size_t end) const noexcept {
    if (len == 0 || start > len || end > len || start > end) return std::nullopt;
    Rtype ttl = 1;
    for (size_t i = start; i < end; ++i) ttl *= static_cast<Rtype>(arr[i]);
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> foldl(Rtype init, Fn fn) const noexcept {
    if (len == 0) return std::nullopt;
    Rtype ttl = init;
    for (size_t i = 0; i < len; ++i) fn(ttl, arr[i]);
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> foldl(size_t start, size_t end, Rtype init, Fn fn) const noexcept {
    if (len == 0 || start > len || end > len || start > end) return std::nullopt;
    Rtype ttl = init;
    for (size_t i = start; i < end; ++i) fn(ttl, arr[i]);
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> reduce(Fn fn) const noexcept {
    if (len == 0) return std::nullopt;
    if (len == 1) return static_cast<Rtype>(arr[0]);
    Rtype ttl = static_cast<Rtype>(arr[0]);
    for (size_t i = 1; i < len; ++i) fn(ttl, static_cast<Rtype>(arr[i]));
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> reduce(size_t start, size_t end, Fn fn) const noexcept {
    if (len == 0 || start >= end || end > len) return std::nullopt;
    Rtype ttl = static_cast<Rtype>(arr[start]);  // was arr[0]
    for (size_t i = start + 1; i < end; ++i) fn(ttl, static_cast<Rtype>(arr[i]));
    return ttl;
  }
};
