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

#include <cstddef>
#include <cstring>
#include <limits>
#include <optional>
#include "handle.hpp"
#include "pair.hpp"

template <size_t N, typename T, ValidHandle HandleType = Handle64>
  requires(N > 0 && N < ((size_t{1} << 31) - 1) &&
           N < static_cast<size_t>(std::numeric_limits<decltype(HandleType::idx)>::max()) &&
           HandleMapItem<T, HandleType>)
class StaticHandleMap {
public:
  using IndexType = decltype(HandleType::idx);

  T items[N]{};
  uint32_t used_len = 0;
  uint32_t unused_len = 0;
  uint32_t unused_items[N]{};
  uint32_t next_unused = 0;

  constexpr StaticHandleMap() noexcept = default;

  template <typename U = T>
    requires std::constructible_from<T, U&&>
  [[nodiscard]] constexpr std::optional<HandleType> add(U&& item) noexcept {
    if (uint32_t i = next_unused; i != 0) {
      T* ptr = &items[i];

      next_unused = unused_items[i];
      unused_items[i] = 0;

      IndexType prev_gen = ptr->handle.gen;
      *ptr = std::forward<U>(item);

      ptr->handle.idx = static_cast<IndexType>(i);
      ptr->handle.gen = static_cast<IndexType>(prev_gen + 1);
      --unused_len;
      return ptr->handle;
    }

    if (used_len == 0) {
      items[0] = T{};
      ++used_len;
    }

    if (used_len == N) {
      return std::nullopt;
    }

    T* ptr = &items[used_len];
    *ptr = std::forward<U>(item);

    ptr->handle.idx = static_cast<IndexType>(used_len);
    ptr->handle.gen = 1;
    ++used_len;
    return ptr->handle;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args&&...>
  [[nodiscard]] constexpr std::optional<HandleType> emplace(Args&&... args) noexcept {
    return add(T(std::forward<Args>(args)...));
  }

  [[nodiscard]] constexpr T* get(HandleType h) noexcept {
    if (h.idx == 0 || static_cast<uint32_t>(h.idx) >= used_len) {
      return nullptr;
    }
    T* e = &items[h.idx];
    return (e->handle == h) ? e : nullptr;
  }

  [[nodiscard]] constexpr const T* get(HandleType h) const noexcept {
    if (h.idx == 0 || static_cast<uint32_t>(h.idx) >= used_len) {
      return nullptr;
    }
    const T* e = &items[h.idx];
    return (e->handle == h) ? e : nullptr;
  }

  constexpr bool remove(HandleType h) noexcept {
    if (h.idx == 0 || static_cast<uint32_t>(h.idx) >= used_len) {
      return false;
    }

    if (T* item = &items[h.idx]; item->handle == h) {
      unused_items[h.idx] = next_unused;
      next_unused = static_cast<uint32_t>(h.idx);
      ++unused_len;
      item->handle.idx = 0;
      return true;
    }

    return false;
  }

  [[nodiscard]] constexpr bool is_valid(HandleType h) const noexcept {
    return h.idx > 0 && static_cast<uint32_t>(h.idx) < used_len && items[h.idx].handle == h;
  }

  [[nodiscard]] constexpr size_t len() const noexcept {
    size_t n = static_cast<size_t>(used_len) - static_cast<size_t>(unused_len);
    return n > 0 ? n - 1 : 0;
  }

  [[nodiscard]] constexpr size_t size() const noexcept {
    return len();
  }
  [[nodiscard]] constexpr bool empty() const noexcept {
    return len() == 0;
  }

  [[nodiscard]] constexpr size_t cap() const noexcept {
    return N - 1;
  }

  constexpr void clear() noexcept {
    if constexpr (std::is_trivially_copyable_v<T>) {
      if !consteval {
        std::memset(this, 0, sizeof(*this));
        return;
      }
    }
    for (uint32_t i = 0; i < used_len; ++i) {
      items[i] = T{};
      unused_items[i] = 0;
    }
    used_len = 0;
    unused_len = 0;
    next_unused = 0;
  }

  template <bool IsConst>
  class Iterator {
  public:
    using MapPtr = std::conditional_t<IsConst, const StaticHandleMap*, StaticHandleMap*>;
    using ItemRef = std::conditional_t<IsConst, const T&, T&>;

    constexpr Iterator(MapPtr map, uint32_t index) noexcept
        : m_map(map),
          m_index(index) {
      skip_unused();
    }

    constexpr Pair<ItemRef, HandleType> operator*() const noexcept {
      ItemRef entry = m_map->items[m_index];
      return {entry, entry.handle};
    }

    constexpr Iterator& operator++() noexcept {
      ++m_index;
      skip_unused();
      return *this;
    }

    constexpr bool operator==(const Iterator& other) const noexcept {
      return m_index == other.m_index && m_map == other.m_map;
    }

  private:
    constexpr void skip_unused() noexcept {
      while (m_index < m_map->used_len && m_map->items[m_index].handle.idx == 0) {
        ++m_index;
      }
    }

    MapPtr m_map;
    uint32_t m_index;
  };

  [[nodiscard]] constexpr Iterator<false> begin() noexcept {
    return Iterator<false>(this, used_len == 0 ? 0 : 1);
  }

  [[nodiscard]] constexpr Iterator<false> end() noexcept {
    return Iterator<false>(this, used_len);
  }

  [[nodiscard]] constexpr Iterator<true> begin() const noexcept {
    return Iterator<true>(this, used_len == 0 ? 0 : 1);
  }

  [[nodiscard]] constexpr Iterator<true> end() const noexcept {
    return Iterator<true>(this, used_len);
  }
};
