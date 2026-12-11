#pragma once

#include <cstddef>
#include <cstdio>

template <typename T, typename S>
struct Pair {
  T x;
  S y;

  constexpr bool operator==(const Pair& other) const {
    return x == other.x && y == other.y;
  }

  template <typename PrintFn, typename PrintFn2>
  constexpr void print(PrintFn printFn, PrintFn2 printFn2) const noexcept {
    std::printf("[");
    printFn(x);
    std::printf(", ");
    printFn2(y);
    std::printf("]\n");
  }
};

// Pair p{1, 2.0f};  -> Pair<int, float>
template <typename T, typename S>
Pair(T, S) -> Pair<T, S>;
