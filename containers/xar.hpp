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

#include <bit>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include "../containers/pair.hpp"
#include "../memory/heap_allocator.hpp"

template <typename T, size_t Shift = 4>
  requires(Shift > 0 && Shift <= (sizeof(size_t) * 8) / 2)
class Xar {
public:
  static constexpr size_t PLATFORM_BITS = sizeof(size_t) * 8;
  static constexpr size_t MAX_SHIFT = PLATFORM_BITS >> 1;
  static constexpr size_t NUM_CHUNKS = PLATFORM_BITS - Shift + 1;

  struct Meta {
    size_t chunk_idx;
    size_t elem_idx;
    size_t chunk_cap;
  };

  MemoryAllocator* alloc;
  T* chunks[NUM_CHUNKS]{};
  size_t count = 0;

  explicit Xar(MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc} {}

  ~Xar() noexcept {
    destroy_all();
  }

  Xar(const Xar& other) noexcept
      : alloc{other.alloc} {
    for (size_t i = 0; i < other.count; ++i) {
      push_back(other[i]);
    }
  }

  Xar& operator=(const Xar& other) noexcept {
    if (this == &other) return *this;
    destroy_all();
    alloc = other.alloc;
    for (size_t i = 0; i < other.count; ++i) {
      push_back(other[i]);
    }
    return *this;
  }

  Xar(Xar&& other) noexcept
      : alloc{other.alloc},
        count{std::exchange(other.count, 0)} {
    for (size_t i = 0; i < NUM_CHUNKS; ++i) {
      chunks[i] = std::exchange(other.chunks[i], nullptr);
    }
  }

  Xar& operator=(Xar&& other) noexcept {
    if (this == &other) return *this;
    destroy_all();
    alloc = other.alloc;
    count = std::exchange(other.count, 0);
    for (size_t i = 0; i < NUM_CHUNKS; ++i) {
      chunks[i] = std::exchange(other.chunks[i], nullptr);
    }
    return *this;
  }

  [[nodiscard]] static constexpr Meta meta_get(size_t index) noexcept {
    size_t elem_idx = index;
    size_t chunk_cap = size_t{1} << Shift;
    size_t chunk_idx = 0;

    size_t index_shift = index >> Shift;
    if (index_shift > 0) {
      constexpr size_t N = PLATFORM_BITS - 1;
      chunk_idx = N - static_cast<size_t>(std::countl_zero(index_shift));
      chunk_cap = size_t{1} << (chunk_idx + Shift);
      elem_idx -= chunk_cap;
      chunk_idx += 1;
    }

    return {chunk_idx, elem_idx, chunk_cap};
  }

  [[nodiscard]] constexpr size_t len() const noexcept {
    return count;
  }
  [[nodiscard]] constexpr size_t size() const noexcept {
    return count;
  }
  [[nodiscard]] constexpr bool empty() const noexcept {
    return count == 0;
  }

  [[nodiscard]] constexpr size_t cap() const noexcept {
    for (size_t i = NUM_CHUNKS; i-- > 0;) {
      if (chunks[i] != nullptr) {
        // chunk 0 alone holds 1<<Shift; chunks 0..i (i>=1) hold 1<<(Shift+i) total.
        return size_t{1} << (Shift + i);
      }
    }
    return 0;
  }

  void clear() noexcept {
    if constexpr (!std::is_trivially_destructible_v<T>) {
      for (size_t i = 0; i < count; ++i) {
        auto [c_idx, e_idx, _] = meta_get(i);
        std::destroy_at(&chunks[c_idx][e_idx]);
      }
    }
    count = 0;
  }

  // Forget all elements WITHOUT running destructors (for owners that have
  // already destroyed them, e.g. FreelistArray). Keeps the chunks.
  void discard() noexcept {
    count = 0;
  }

  [[nodiscard]] T& operator[](size_t index) noexcept {
    assert(index < count);
    auto [c_idx, e_idx, _] = meta_get(index);
    return chunks[c_idx][e_idx];
  }

  [[nodiscard]] const T& operator[](size_t index) const noexcept {
    assert(index < count);
    auto [c_idx, e_idx, _] = meta_get(index);
    return chunks[c_idx][e_idx];
  }

  [[nodiscard]] T* get_ptr(size_t index) noexcept {
    assert(index < count);
    auto [c_idx, e_idx, _] = meta_get(index);
    return &chunks[c_idx][e_idx];
  }

  [[nodiscard]] const T* get_ptr(size_t index) const noexcept {
    assert(index < count);
    auto [c_idx, e_idx, _] = meta_get(index);
    return &chunks[c_idx][e_idx];
  }

  [[nodiscard]] T* get_ptr_unsafe(size_t index) noexcept {
    auto [c_idx, e_idx, _] = meta_get(index);
    return &chunks[c_idx][e_idx];
  }

  [[nodiscard]] const T* get_ptr_unsafe(size_t index) const noexcept {
    auto [c_idx, e_idx, _] = meta_get(index);
    return &chunks[c_idx][e_idx];
  }

  template <typename... Args>
    requires std::constructible_from<T, Args&&...>
  T* emplace_back_and_get_ptr(Args&&... args) noexcept {
    auto [c_idx, e_idx, c_cap] = meta_get(count);
    if (chunks[c_idx] == nullptr) {
      if (c_cap * sizeof(T) > alloc->getChunkSize()) panic("Xar: chunk does not fit in allocator");
      void* mem = alloc->allocate(c_cap * sizeof(T), alignof(T));
      if (!mem) panic("Xar: allocation failed");
      chunks[c_idx] = static_cast<T*>(mem);
    }
    T* slot = &chunks[c_idx][e_idx];
    std::construct_at(slot, std::forward<Args>(args)...);
    ++count;
    return slot;
  }

  template <typename U = T>
    requires std::constructible_from<T, U&&>
  T* push_back_and_get_ptr(U&& value) noexcept {
    return emplace_back_and_get_ptr(std::forward<U>(value));
  }

  template <typename U = T>
    requires std::constructible_from<T, U&&>
  void push_back(U&& value) noexcept {
    (void)emplace_back_and_get_ptr(std::forward<U>(value));
  }

  template <typename... Args>
    requires std::constructible_from<T, Args&&...>
  T& emplace_back(Args&&... args) noexcept {
    return *emplace_back_and_get_ptr(std::forward<Args>(args)...);
  }

  T pop() noexcept {
    assert(count > 0);
    size_t index = count - 1;
    auto [c_idx, e_idx, _] = meta_get(index);
    T* slot = &chunks[c_idx][e_idx];
    T val = std::move(*slot);
    std::destroy_at(slot);
    --count;
    return val;
  }

  [[nodiscard]] std::optional<T> pop_safe() noexcept {
    if (count == 0) return std::nullopt;
    return pop();
  }

  void unordered_remove(size_t index) noexcept {
    assert(index < count);
    size_t last = count - 1;
    if (index != last) {
      (*this)[index] = std::move((*this)[last]);
    }
    auto [c_idx, e_idx, _] = meta_get(last);
    std::destroy_at(&chunks[c_idx][e_idx]);
    --count;
  }

  [[nodiscard]] Pair<size_t, bool> linear_search(const T& elem) const noexcept
    requires std::equality_comparable<T>
  {
    for (size_t i = 0; i < count; ++i) {
      if ((*this)[i] == elem) {
        return {i, true};
      }
    }
    return {static_cast<size_t>(-1), false};
  }

  template <bool IsConst>
  class Iterator {
  public:
    using XarPtr = std::conditional_t<IsConst, const Xar*, Xar*>;
    using ElemRef = std::conditional_t<IsConst, const T&, T&>;

    Iterator(XarPtr xar, size_t idx) noexcept
        : m_xar(xar),
          m_idx(idx) {}

    Pair<ElemRef, size_t> operator*() const noexcept {
      return {(*m_xar)[m_idx], m_idx};
    }

    Iterator& operator++() noexcept {
      ++m_idx;
      return *this;
    }

    bool operator==(const Iterator& other) const noexcept {
      return m_idx == other.m_idx && m_xar == other.m_xar;
    }

  private:
    XarPtr m_xar;
    size_t m_idx;
  };

  [[nodiscard]] Iterator<false> begin() noexcept {
    return Iterator<false>(this, 0);
  }
  [[nodiscard]] Iterator<false> end() noexcept {
    return Iterator<false>(this, count);
  }
  [[nodiscard]] Iterator<true> begin() const noexcept {
    return Iterator<true>(this, 0);
  }
  [[nodiscard]] Iterator<true> end() const noexcept {
    return Iterator<true>(this, count);
  }

private:
  void destroy_all() noexcept {
    clear();
    if (alloc && alloc->canAlwaysFree()) {
      for (size_t i = NUM_CHUNKS; i-- > 0;) {
        if (chunks[i] != nullptr) {
          alloc->free(chunks[i]);
          chunks[i] = nullptr;
        }
      }
    } else {
      for (size_t i = 0; i < NUM_CHUNKS; ++i) {
        chunks[i] = nullptr;
      }
    }
  }
};
