#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string_view>
#include "pair.hpp"

template <size_t N>
class Str {
public:
  char ptr[N + 1]{};

public:
  constexpr Str(const char (&str)[N + 1]) noexcept {
    for (size_t i = 0; i < N; ++i) ptr[i] = str[i];
    ptr[N] = '\0';
  }

  ~Str() noexcept = default;
  constexpr Str(const Str& other) noexcept = default;
  constexpr Str(Str&& other) noexcept = default;
  constexpr Str& operator=(const Str& other) noexcept = default;
  constexpr Str& operator=(Str&& other) noexcept = default;

  // Length-aware comparisons (strcmp needed <cstring>, which wasn't included,
  // and stopped at embedded NULs). Also comparable across different N.
  constexpr bool operator==(std::string_view str) const noexcept {
    return toStringView() == str;
  }

  constexpr bool operator==(const char* str) const noexcept {
    return toStringView() == std::string_view{str};
  }

  template <size_t M>
  constexpr bool operator==(const Str<M>& str) const noexcept {
    return toStringView() == str.toStringView();
  }

  constexpr const char* c_str() const noexcept {
    return ptr;
  }

  constexpr operator std::string_view() const noexcept {
    return toStringView();
  }

  constexpr char& operator[](size_t i) noexcept {
    return ptr[i];
  }

  constexpr const char& operator[](size_t i) const noexcept {
    return ptr[i];
  }

  std::optional<char&> at(size_t i) noexcept {
    if (i >= N) return std::nullopt;
    return ptr[i];
  }

  std::optional<const char&> at(size_t i) const noexcept {
    if (i >= N) return std::nullopt;
    return ptr[i];
  }

  constexpr size_t size() const noexcept {
    return N;
  }

  constexpr char* begin() noexcept {
    return ptr;
  }

  constexpr char* end() noexcept {
    return ptr + N;
  }

  constexpr const char* begin() const noexcept {
    return ptr;
  }

  constexpr const char* end() const noexcept {
    return ptr + N;
  }

  void print() const noexcept {
    std::printf("%s", ptr);
  }

  void println() const noexcept {
    std::printf("%s\n", ptr);
  }

  constexpr char first() const noexcept {
    return ptr[0];
  }

  constexpr char last() const noexcept
    requires(N > 0)
  {
    return ptr[N - 1];
  }

  constexpr std::string_view toStringView() const noexcept {
    return std::string_view(ptr, N);
  }

  // Inclusive [start, end], clamped (used to read out of bounds, and
  // `end = N - 1` underflowed for an empty Str).
  constexpr std::string_view slice(size_t start, size_t end = SIZE_MAX) const noexcept {
    if (start >= N || end < start) return {};
    if (end >= N) end = N - 1;
    return std::string_view(ptr + start, end - start + 1);
  }

  constexpr bool containsChar(char x) const noexcept {
    for (size_t i = 0; i < N; i++)
      if (ptr[i] == x) return true;
    return false;
  }

  constexpr std::optional<size_t> findChar(char x) const noexcept {
    for (size_t i = 0; i < N; i++)
      if (ptr[i] == x) return i;
    return std::nullopt;
  }

  constexpr bool containsSubStr(std::string_view sub) const noexcept {
    return toStringView().find(sub) != std::string_view::npos;
  }

  template <typename P = Pair<size_t, size_t>>
  std::optional<P> findSubStr(std::string_view sub) const noexcept {
    if (sub.empty()) return std::nullopt;
    const size_t i = toStringView().find(sub);
    if (i == std::string_view::npos) return std::nullopt;
    return P{i, i + sub.size() - 1};
  }
};

// N is in a non-deduced context (`N + 1`), so `Str s("hello");` could not
// compile without this guide. Now it deduces Str<5>.
template <size_t M>
Str(const char (&)[M]) -> Str<M - 1>;
