#!/bin/sh
# Test build used here: GCC 13 / Clang 18 in C++23 mode + test stubs.
set -e
cd "$(dirname "$0")"
CXX=${CXX:-g++}
$CXX -std=c++23 -g -O1 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined \
  test_all.cpp -o test_all
./test_all
