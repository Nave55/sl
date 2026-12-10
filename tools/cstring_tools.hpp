#pragma once

#include "../containers/pair.hpp"
#include "../containers/vector.hpp"
#include "../memory/allocators.hpp"

constexpr Pair<char*, char*> splitOnce(const char* str, const char* delim,
                                       MemoryAllocator& alloc = heap_alloc) {
  const char* d = std::strstr(str, delim);
  if (!d) return {nullptr, nullptr};

  size_t left_len = d - str;
  size_t delim_len = std::strlen(delim);
  const char* right = d + delim_len;

  char* left = static_cast<char*>(alloc.allocate(left_len + 1, alignof(char*)));
  char* right_copy = static_cast<char*>(alloc.allocate(std::strlen(right) + 1, alignof(char*)));

  std::memcpy(left, str, left_len);
  left[left_len] = '\0';

  std::strcpy(right_copy, right);

  return {left, right_copy};
}

template <size_t N = 8>
constexpr Vector<char*> split(const char* str, const char* delim,
                              MemoryAllocator& alloc = heap_alloc) {
  Vector<char*> parts(N, alloc);
  if (!str || !delim || *delim == '\0') return parts;

  size_t delim_len = std::strlen(delim);
  const char* start = str;

  while (true) {
    const char* found = std::strstr(start, delim);
    size_t len = found ? static_cast<size_t>(found - start) : std::strlen(start);

    char* copy = static_cast<char*>(alloc.allocate(len + 1, alignof(char)));
    std::memcpy(copy, start, len);
    copy[len] = '\0';
    parts.pushBack(copy);

    if (!found) break;
    start = found + delim_len;
  }

  return parts;
}
