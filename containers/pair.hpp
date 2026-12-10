#pragma once

#include <cstddef>
#include <cstdio>

template <typename T, typename S>
struct Pair {
  T x;
  S y;

  bool operator==(const Pair& other) const {
    return x == other.x && y == other.y;
  }

  template <typename PrintFn, typename PrintFn2>
  constexpr void print(PrintFn printFn, PrintFn2 printFn2) const noexcept {
    std::printf("[");
    printFn(x);
    printf(", ");
    printFn2(y);
    printf("]\n");
  }
};
