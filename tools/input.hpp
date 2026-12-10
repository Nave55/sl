#pragma once

#include "../containers/fixed_vector.hpp"
#include "../containers/string.hpp"
#include "../containers/vector.hpp"

constexpr void readFile(Vector<String>& vec, const char* path) {
  FILE* file = std::fopen(path, "r");
  if (file == nullptr) std::perror("Error opening file");

  char line[1024];
  while (std::fgets(line, sizeof(line), file) != nullptr) {
    vec.emplaceBack(String(line));
  }

  std::fclose(file);
}

template <typename Fn>
constexpr void readFile(Vector<String>& vec, const char* path, Fn fn) {
  FILE* file = std::fopen(path, "r");
  if (file == nullptr) std::perror("Error opening file");

  char line[1024];
  while (std::fgets(line, sizeof(line), file) != nullptr) {
    vec.emplaceBack(fn(line));
  }

  std::fclose(file);
}

template <typename T, size_t N>
constexpr void readFile(FixedVector<T, N>& vec, const char* path) {
  FILE* file = std::fopen(path, "r");
  if (file == nullptr) std::perror("Error opening file");

  char line[1024];
  while (std::fgets(line, sizeof(line), file) != nullptr) {
    vec.emplaceBack(String(line));
  }

  std::fclose(file);
}

template <typename T, size_t N, typename Fn>
constexpr void readFile(FixedVector<T, N>& vec, const char* path, Fn fn) {
  FILE* file = std::fopen(path, "r");
  if (file == nullptr) std::perror("Error opening file");

  char line[1024];
  while (std::fgets(line, sizeof(line), file) != nullptr) {
    vec.emplaceBack(fn(line));
  }

  std::fclose(file);
}
