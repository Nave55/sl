/*
Ported and adapted from Odin's core library (`core:container/xar` and `core:container/handle_map`).
Altered source version: translated from Odin to C++26 for `sl`.

Original Odin License (zlib):
Copyright (c) 2016-2025 Ginger Bill. All rights reserved.

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
*/

#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

// ============================================================================
// Handle Types
// ============================================================================

template <std::unsigned_integral IndexT>
struct Handle {
  IndexT idx = 0;
  IndexT gen = 0;

  constexpr bool operator==(const Handle&) const noexcept = default;
  constexpr explicit operator bool() const noexcept {
    return idx != 0;
  }
};

using Handle16 = Handle<uint8_t>;   // Max 254 (1<<8 - 2) items
using Handle32 = Handle<uint16_t>;  // Max 65,534 (1<<16 - 2) items
using Handle64 = Handle<uint32_t>;  // Max 4,294,967,294 (1<<32 - 2) items

template <typename H>
concept ValidHandle = requires {
  typename H;
  requires std::unsigned_integral<std::remove_cvref_t<decltype(std::declval<H>().idx)>>;
  requires std::unsigned_integral<std::remove_cvref_t<decltype(std::declval<H>().gen)>>;
  requires std::same_as<std::remove_cvref_t<decltype(std::declval<H>().idx)>,
                        std::remove_cvref_t<decltype(std::declval<H>().gen)>>;
  requires std::equality_comparable<H>;
};

template <typename T, typename H>
concept HandleMapItem = ValidHandle<H> && requires(T item) {
  { item.handle } -> std::same_as<H&>;
};

template <typename Map, typename T>
[[nodiscard]] constexpr auto add(Map& map, T&& item) noexcept {
  return map.add(std::forward<T>(item));
}

template <typename Map, ValidHandle H>
[[nodiscard]] constexpr auto get(Map& map, H h) noexcept {
  return map.get(h);
}

template <typename Map, ValidHandle H>
constexpr bool remove(Map& map, H h) noexcept {
  return map.remove(h);
}

template <typename Map, ValidHandle H>
[[nodiscard]] constexpr bool is_valid(const Map& map, H h) noexcept {
  return map.is_valid(h);
}

template <typename Map>
[[nodiscard]] constexpr size_t len(const Map& map) noexcept {
  return map.len();
}

template <typename Map>
[[nodiscard]] constexpr size_t cap(const Map& map) noexcept {
  return map.cap();
}

template <typename Map>
constexpr void clear(Map& map) noexcept {
  map.clear();
}
