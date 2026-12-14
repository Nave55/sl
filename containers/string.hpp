#pragma once

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string_view>
#include "../memory/heap_allocator.hpp"
#include "pair.hpp"

class String {
private:
  MemoryAllocator* m_alloc;

public:
  size_t len = 0;
  size_t cap = 0;
  char* ptr{nullptr};

public:
  // Invariants:
  // len <= cap
  // allocation size == cap + 1
  // ptr[len] == '\0'

  // empty string with initial capacity (including room for '\0')
  explicit String(size_t init_cap = 16, MemoryAllocator& alloc = heap_alloc) noexcept
      : m_alloc{&alloc},
        len{0},
        cap{std::max<size_t>(1, init_cap)},
        ptr{m_allocate(cap)} {
    ptr[0] = '\0';
  }

  // from C-string
  explicit String(const char* str, MemoryAllocator& alloc = heap_alloc) noexcept
      : String(std::string_view{str}, alloc) {}

  // from C-string with capacity
  explicit String(const char* str, size_t init_cap, MemoryAllocator& alloc = heap_alloc) noexcept
      : m_alloc{&alloc},
        len{std::strlen(str)} {
    if (init_cap < len) panic("String(cap): capacity too small for input string");
    cap = std::max<size_t>(1, init_cap);
    ptr = m_allocate(cap);
    std::memcpy(ptr, str, len + 1);  // includes '\0'
  }

  // from any string_view (not necessarily NUL-terminated)
  explicit String(std::string_view sv, MemoryAllocator& alloc = heap_alloc) noexcept
      : m_alloc{&alloc},
        len{sv.size()},
        cap{std::max<size_t>(1, sv.size())},
        ptr{m_allocate(cap)} {
    if (len) std::memcpy(ptr, sv.data(), len);
    ptr[len] = '\0';
  }

  ~String() noexcept {
    if (ptr && m_alloc->canAlwaysFree()) m_alloc->free(ptr);
  }

  String(const String& str) noexcept
      : m_alloc{str.m_alloc},
        len{str.len},
        cap{std::max<size_t>(1, str.len)},
        ptr{m_allocate(cap)} {
    if (str.ptr) std::memcpy(ptr, str.ptr, len);
    ptr[len] = '\0';
  }

  String(String&& str) noexcept
      : m_alloc{str.m_alloc},
        len{str.len},
        cap{str.cap},
        ptr{str.ptr} {
    str.ptr = nullptr;
    str.len = 0;
    str.cap = 0;
  }

  String& operator=(const String& other) noexcept {
    if (this == &other) return *this;
    String copy(other);
    return *this = std::move(copy);
  }

  String& operator=(String&& other) noexcept {
    if (this == &other) return *this;

    if (ptr && m_alloc->canAlwaysFree()) m_alloc->free(ptr);

    m_alloc = other.m_alloc;
    len = other.len;
    cap = other.cap;
    ptr = other.ptr;

    other.ptr = nullptr;
    other.len = 0;
    other.cap = 0;

    return *this;
  };

  // Length-aware (strcmp broke on embedded NULs and on moved-from strings).
  bool operator==(std::string_view str) const noexcept {
    return toStringView() == str;
  }

  bool operator==(const char* str) const noexcept {
    return toStringView() == std::string_view{str};
  }

  bool operator==(const String& str) const noexcept {
    return toStringView() == str.toStringView();
  }

  const char* c_str() const noexcept {
    return ptr ? ptr : "";
  }

  char& operator[](size_t i) noexcept {
    return ptr[i];
  }

  const char& operator[](size_t i) const noexcept {
    return ptr[i];
  }

  std::optional<char&> at(size_t i) noexcept {
    if (i >= len) return std::nullopt;
    return ptr[i];
  }

  std::optional<const char&> at(size_t i) const noexcept {
    if (i >= len) return std::nullopt;
    return ptr[i];
  }

  String& operator+=(char c) noexcept {
    pushBack(c);
    return *this;
  }

  String& operator+=(const char* str) noexcept {
    return append(std::string_view{str});
  }

  String& operator+=(std::string_view str) noexcept {
    return append(str);
  }

  String& operator+=(const String& str) noexcept {
    return append(str.toStringView());
  }

  String& append(std::string_view str) noexcept {
    const size_t n = str.size();
    if (n == 0) return *this;
    if (len + n > cap) {
      // `str` may point into our own buffer, which the resize may move.
      const bool aliases = ptr && str.data() >= ptr && str.data() <= ptr + len;
      const size_t off = aliases ? static_cast<size_t>(str.data() - ptr) : 0;
      m_resizeCapacity(std::max(cap * 2, len + n));
      if (aliases) str = std::string_view(ptr + off, n);
    }
    std::memmove(ptr + len, str.data(), n);
    len += n;
    ptr[len] = '\0';
    return *this;
  }

  size_t size() const noexcept {
    return len;
  }

  char* begin() const noexcept {
    return ptr;
  }

  char* end() const noexcept {
    return ptr + len;
  }

  void print() const noexcept {
    std::printf("%s", ptr);
  }

  void println() const noexcept {
    std::printf("%s\n", ptr);
  }

  void printInfo() const noexcept {
    std::printf("length: %zu, capacity: %zu\n", len, cap);
  }

  bool empty() const noexcept {
    return len == 0;
  }

  char first() const noexcept {
    return ptr[0];
  }

  char last() const noexcept {
    return ptr[len - 1];
  }

  std::optional<char> firstSafe() const noexcept {
    if (len == 0) return std::nullopt;
    return ptr[0];
  }

  std::optional<char> lastSafe() const noexcept {
    if (len == 0) return std::nullopt;
    return ptr[len - 1];
  }

  std::string_view toStringView() const noexcept {
    return ptr ? std::string_view(ptr, len) : std::string_view{};
  }

  operator std::string_view() const noexcept {
    return toStringView();
  }

  // Inclusive [start, end]. Out-of-range is clamped instead of throwing
  // (string_view::substr throws std::out_of_range from a noexcept function).
  std::string_view slice(size_t start, size_t end) const noexcept {
    if (start >= len || end < start) return {};
    if (end >= len) end = len - 1;
    return std::string_view(ptr + start, end - start + 1);
  }

  void clear() noexcept {
    len = 0;
    if (ptr) ptr[0] = '\0';
  }

  void rtrim() noexcept {
    while (len > 0 && isspace((unsigned char)ptr[len - 1])) {
      ptr[--len] = '\0';
    }
  }

  void ltrim() noexcept {
    size_t i = 0;

    while (i < len && isspace(static_cast<unsigned char>(ptr[i]))) i++;

    if (i == 0) return;
    if (i == len) {
      ptr[0] = '\0';
      len = 0;
      return;
    }

    memmove(ptr, ptr + i, len - i);

    len -= i;
    ptr[len] = '\0';
  }

  void trim() noexcept {
    ltrim();
    rtrim();
  }

  void toLower() noexcept {
    for (size_t i = 0; i < len; ++i)
      if (ptr[i] >= 'A' && ptr[i] <= 'Z') ptr[i] = static_cast<char>(ptr[i] + ('a' - 'A'));
  }

  void toUpper() noexcept {
    for (size_t i = 0; i < len; ++i)
      if (ptr[i] >= 'a' && ptr[i] <= 'z') ptr[i] = static_cast<char>(ptr[i] - ('a' - 'A'));
  }

  void sort() noexcept {
    std::sort(begin(), end());
  }

  void sortDescending() noexcept {
    std::sort(begin(), end(), [](const char& a, const char& b) { return a > b; });
  }

  template <typename F>
  void sortCustom(F func) noexcept {
    std::sort(begin(), end(), func);
  }

  void reverse() noexcept {
    for (size_t i = 0; i < len / 2; i++) std::swap(ptr[i], ptr[len - 1 - i]);
  }

  bool containsChar(char x) const noexcept {
    for (size_t i = 0; i < len; i++) {
      if (ptr[i] == x) return true;
    }
    return false;
  }

  std::optional<size_t> findChar(char x) const noexcept {
    for (size_t i = 0; i < len; i++)
      if (ptr[i] == x) return i;
    return std::nullopt;
  }

  bool containsSubStr(std::string_view sub) const noexcept {
    return toStringView().find(sub) != std::string_view::npos;
  }

  template <typename P = Pair<size_t, size_t>>
  std::optional<P> findSubStr(std::string_view sub) const noexcept {
    if (sub.empty()) return std::nullopt;
    const size_t i = toStringView().find(sub);
    if (i == std::string_view::npos) return std::nullopt;
    return P{i, i + sub.size() - 1};
  }

  void reserve(size_t new_cap) noexcept {
    if (new_cap > cap) m_resizeCapacity(new_cap);
  }

  void shrink(size_t new_size) noexcept {
    if (new_size < cap && new_size >= len) m_resizeCapacity(new_size);
  }

  void shrinkToFit() noexcept {
    if (len < cap) m_resizeCapacity(len);
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, char>
  void pushBack(S&& val) noexcept {
    if (len >= cap) m_resizeCapacity(std::max<size_t>(1, cap * 2));
    ptr[len++] = std::forward<S>(val);
    ptr[len] = '\0';
  }

  template <typename S>
    requires std::is_same_v<std::remove_cvref_t<S>, char>
  void insert(S&& val, size_t ind) noexcept {
    if (ind > len) ind = len;
    if (len >= cap) m_resizeCapacity(std::max<size_t>(1, cap * 2));
    std::memmove(ptr + ind + 1, ptr + ind, len - ind + 1);
    ptr[ind] = std::forward<S>(val);
    ++len;
  }

  void pop() noexcept {
    if (len > 0) {
      ptr[--len] = '\0';
    }
  }

  std::optional<char> popBack() noexcept {
    if (len == 0) return std::nullopt;
    char val = ptr[len - 1];
    ptr[--len] = '\0';
    return val;
  }

  char popBackUnsafe() noexcept {
    char val = ptr[len - 1];
    ptr[--len] = '\0';
    return val;
  }

  void orderedRemove(size_t ind) noexcept {
    if (ind >= len) return;
    memmove(ptr + ind, ptr + ind + 1, (len - ind - 1));
    ptr[--len] = '\0';
  }

  void unorderedRemove(size_t ind) noexcept {
    if (ind >= len) return;
    ptr[ind] = ptr[len - 1];
    ptr[--len] = '\0';
  }

  // O(n) single pass (was O(n^2) via repeated orderedRemove).
  void deleteVal(char val) noexcept {
    size_t w = 0;
    for (size_t r = 0; r < len; ++r)
      if (ptr[r] != val) ptr[w++] = ptr[r];
    len = w;
    if (ptr) ptr[len] = '\0';
  }

  void deleteValUnordered(char val) noexcept {
    for (size_t i = len; i-- > 0;)
      if (ptr[i] == val) unorderedRemove(i);
  }

  void deleteSubStr(std::string_view str) noexcept {
    auto sub = findSubStr(str);
    if (sub.has_value()) {
      auto [l, r] = sub.value();
      memmove(ptr + l, ptr + r + 1, len - r);
      len -= r - l + 1;
      ptr[len] = '\0';
    }
  }

private:
  char* m_allocate(size_t capacity) noexcept {
    if (capacity + 1 > m_alloc->getChunkSize())
      panic("String capacity does not fit in the allocator's chunk size");
    char* p = static_cast<char*>(m_alloc->allocate(capacity + 1, alignof(char)));
    if (!p) panic("String: allocation failed");
    return p;
  }

  void m_resizeCapacity(size_t new_cap) noexcept {
    if (new_cap < len) panic("String resize less than length");
    size_t old_bytes = (cap + 1) * sizeof(char);
    size_t new_bytes = (new_cap + 1) * sizeof(char);

    if (new_bytes > m_alloc->getChunkSize())
      panic("String capacity does not fit in the allocator's chunk size");

    if (m_alloc->canResize()) {
      char* new_str =
          static_cast<char*>(m_alloc->resize(ptr, ptr ? old_bytes : 0, new_bytes, alignof(char)));
      if (!new_str) panic("Allocator resize failed");

      ptr = new_str;
      cap = new_cap;
    } else {
      char* new_str =
          static_cast<char*>(m_alloc->allocate(sizeof(char) * (new_cap + 1), alignof(char)));
      if (!new_str) panic("Allocator resize failed");

      if (ptr)
        std::memcpy(new_str, ptr, len + 1);  // include '\0'
      else
        new_str[0] = '\0';

      if (ptr && m_alloc->canAlwaysFree()) m_alloc->free(ptr);
      ptr = new_str;
      cap = new_cap;
    }
  }
};
