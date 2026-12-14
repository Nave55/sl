#pragma once

#include "../containers/pair.hpp"
#include "../containers/str.hpp"
#include "../containers/string.hpp"
#include "../containers/vec.hpp"

// prints mostly for use in container prints
inline void printDigit(int v) noexcept {
  printf("%d", v);
}

inline void printSizet(size_t v) noexcept {
  printf("%zu", v);
}

inline void printFloat(float v) noexcept {
  printf("%f", v);
}

inline void printCharStar(const char* s) noexcept {
  printf("%s", s);
}

inline void printChar(char c) noexcept {
  printf("%c", c);
}

inline void printString(const String& s) noexcept {
  s.print();
}

template <size_t N>
inline void printStr(const Str<N>& s) noexcept {
  s.print();
}

template <typename A, typename B, typename PrintFn, typename PrintFn2>
inline void printPair(const Pair<A, B>& s, PrintFn printFn, PrintFn2 printFn2) noexcept {
  s.print(printFn, printFn2);
}

template <typename T, typename PrintFn>
inline void printVec2(const Vec2<T>& s, PrintFn printFn) noexcept {
  s.print(printFn);
}

template <typename T, typename PrintFn>
inline void printVec3(const Vec2<T>& s, PrintFn printFn) noexcept {
  s.print(printFn);
}

// overloads for generic printing

inline void printVal(int v) noexcept {
  printf("%d", v);
}

inline void printVal(size_t v) noexcept {
  printf("%zu", v);
}

inline void printVal(float v) noexcept {
  printf("%f", v);
}

inline void printVal(const char* s) noexcept {
  printf("%s", s);
}

inline void printVal(char c) noexcept {
  printf("%c", c);
}

inline void printVal(const String& s) noexcept {
  s.print();
}

template <size_t N>
inline void printVal(const Str<N>& s) noexcept {
  s.print();
}

template <typename A, typename B, typename PrintFn, typename PrintFn2>
inline void printVal(Pair<A, B> s, PrintFn printFn, PrintFn2 printFn2) noexcept {
  s.print(printFn, printFn2);
}

template <typename T>
inline void printValN(const T& val) {
  printVal(val);
  printf("\n");
}

template <typename T>
inline void printValN(const char* msg, const T& val) {
  printf("%s", msg);
  printVal(val);
  printf("\n");
}
