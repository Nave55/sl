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

#include <limits>
#include "handle.hpp"
#include "xar.hpp"

template <typename T, ValidHandle HandleType = Handle64>
  requires HandleMapItem<T, HandleType>
class DynamicHandleMap {
public:
  using IndexType = decltype(HandleType::idx);

  Xar<T, 4> items;
  Xar<uint32_t, 4> unused_items;

  explicit DynamicHandleMap(MemoryAllocator& alloc = heap_alloc) noexcept
      : items(alloc),
        unused_items(alloc) {}

  template <typename U = T>
    requires std::constructible_from<T, U&&>
  [[nodiscard]] HandleType add(U&& item) noexcept {
    if (unused_items.len() > 0) {
      uint32_t i = unused_items.pop();
      T* ptr = items.get_ptr_unsafe(i);
      IndexType prev_gen = ptr->handle.gen;
      *ptr = std::forward<U>(item);

      ptr->handle.idx = static_cast<IndexType>(i);
      ptr->handle.gen = static_cast<IndexType>(prev_gen + 1);
      return ptr->handle;
    }

    if (items.len() == 0) {
      items.emplace_back();
    }

    // e.g. Handle16 has a u8 index: item 256 would silently alias index 0.
    if (items.len() > static_cast<size_t>(std::numeric_limits<IndexType>::max())) {
      return HandleType{};  // invalid handle (idx == 0): map is full
    }

    T* ptr = items.push_back_and_get_ptr(std::forward<U>(item));
    size_t i = items.len() - 1;

    ptr->handle.idx = static_cast<IndexType>(i);
    ptr->handle.gen = 1;
    return ptr->handle;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args&&...>
  [[nodiscard]] HandleType emplace(Args&&... args) noexcept {
    return add(T(std::forward<Args>(args)...));
  }

  [[nodiscard]] T* get(HandleType h) noexcept {
    if (h.idx == 0 || static_cast<size_t>(h.idx) >= items.len()) {
      return nullptr;
    }
    T* e = items.get_ptr_unsafe(h.idx);
    return (e->handle == h) ? e : nullptr;
  }

  [[nodiscard]] const T* get(HandleType h) const noexcept {
    if (h.idx == 0 || static_cast<size_t>(h.idx) >= items.len()) {
      return nullptr;
    }
    const T* e = items.get_ptr_unsafe(h.idx);
    return (e->handle == h) ? e : nullptr;
  }

  bool remove(HandleType h) noexcept {
    if (h.idx == 0 || static_cast<size_t>(h.idx) >= items.len()) {
      return false;
    }
    T* item = items.get_ptr(h.idx);
    if (item->handle == h) {
      unused_items.push_back(static_cast<uint32_t>(h.idx));
      item->handle.idx = 0;
      return true;
    }
    return false;
  }

  [[nodiscard]] bool is_valid(HandleType h) const noexcept {
    return h.idx > 0 && static_cast<size_t>(h.idx) < items.len() &&
           items.get_ptr_unsafe(h.idx)->handle == h;
  }

  [[nodiscard]] size_t len() const noexcept {
    size_t n = items.len() - unused_items.len();
    return n > 0 ? n - 1 : 0;
  }

  [[nodiscard]] size_t size() const noexcept {
    return len();
  }
  [[nodiscard]] bool empty() const noexcept {
    return len() == 0;
  }

  [[nodiscard]] size_t cap() const noexcept {
    size_t n = items.cap();
    return n > 0 ? n - 1 : 0;
  }

  void clear() noexcept {
    items.clear();
    unused_items.clear();
  }

  template <bool IsConst>
  class Iterator {
  public:
    using MapPtr = std::conditional_t<IsConst, const DynamicHandleMap*, DynamicHandleMap*>;
    using ItemRef = std::conditional_t<IsConst, const T&, T&>;

    Iterator(MapPtr map, size_t index) noexcept
        : m_map(map),
          m_index(index) {
      skip_unused();
    }

    Pair<ItemRef, HandleType> operator*() const noexcept {
      ItemRef entry = *m_map->items.get_ptr_unsafe(m_index);
      return {entry, entry.handle};
    }

    Iterator& operator++() noexcept {
      ++m_index;
      skip_unused();
      return *this;
    }

    bool operator==(const Iterator& other) const noexcept {
      return m_index == other.m_index && m_map == other.m_map;
    }

  private:
    void skip_unused() noexcept {
      while (m_index < m_map->items.len() &&
             m_map->items.get_ptr_unsafe(m_index)->handle.idx == 0) {
        ++m_index;
      }
    }

    MapPtr m_map;
    size_t m_index;
  };

  [[nodiscard]] Iterator<false> begin() noexcept {
    return Iterator<false>(this, items.len() == 0 ? 0 : 1);
  }

  [[nodiscard]] Iterator<false> end() noexcept {
    return Iterator<false>(this, items.len());
  }

  [[nodiscard]] Iterator<true> begin() const noexcept {
    return Iterator<true>(this, items.len() == 0 ? 0 : 1);
  }

  [[nodiscard]] Iterator<true> end() const noexcept {
    return Iterator<true>(this, items.len());
  }
};
