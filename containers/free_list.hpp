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

#include <cstring>
#include <memory>
#include "xar.hpp"

template <typename T, size_t Shift = 4>
  requires(Shift > 0 && Shift <= Xar<T, Shift>::MAX_SHIFT && sizeof(T) >= sizeof(T*))
class FreelistArray {
public:
  explicit FreelistArray(MemoryAllocator& alloc = heap_alloc) noexcept
      : m_array(alloc),
        m_freed(alloc),
        m_freelist(nullptr) {}

  ~FreelistArray() noexcept {
    clear();
  }

  FreelistArray(const FreelistArray&) = delete;
  FreelistArray& operator=(const FreelistArray&) = delete;

  FreelistArray(FreelistArray&& other) noexcept
      : m_array(std::move(other.m_array)),
        m_freed(std::move(other.m_freed)),
        m_freelist(std::exchange(other.m_freelist, nullptr)),
        m_free_count(std::exchange(other.m_free_count, 0)) {}

  FreelistArray& operator=(FreelistArray&& other) noexcept {
    if (this != &other) {
      clear();
      m_array = std::move(other.m_array);
      m_freed = std::move(other.m_freed);
      m_freelist = std::exchange(other.m_freelist, nullptr);
      m_free_count = std::exchange(other.m_free_count, 0);
    }
    return *this;
  }

  void clear() noexcept {
    if constexpr (!std::is_trivially_destructible_v<T>) {
      for (size_t i = 0; i < m_array.len(); ++i) {
        if (!is_freed(i)) {
          std::destroy_at(&m_array[i]);
        }
      }
    }
    // Elements are already destroyed (and freed slots hold free-list links,
    // not live objects), so Xar::clear() would destroy them a second time.
    m_array.discard();
    m_freed.clear();
    m_freelist = nullptr;
    m_free_count = 0;
  }

  template <typename U = T>
    requires std::constructible_from<T, U&&>
  [[nodiscard]] Pair<T*, size_t> push_with_index(U&& value) noexcept {
    if (m_freelist != nullptr) {
      T* slot = m_freelist;
      auto [idx, found] = linear_search(slot);
      assert(found && "Corrupted freelist pointer");

      m_freelist = read_next_free(slot);
      std::construct_at(slot, std::forward<U>(value));
      m_freed[idx] = 0;
      --m_free_count;
      return {slot, idx};
    }

    size_t idx = m_array.len();
    T* ptr = m_array.push_back_and_get_ptr(std::forward<U>(value));
    m_freed.push_back(uint8_t{0});
    return {ptr, idx};
  }

  template <typename U = T>
    requires std::constructible_from<T, U&&>
  [[nodiscard]] T* push(U&& value) noexcept {
    return push_with_index(std::forward<U>(value)).x;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args&&...>
  [[nodiscard]] Pair<T*, size_t> emplace_with_index(Args&&... args) noexcept {
    if (m_freelist != nullptr) {
      T* slot = m_freelist;
      auto [idx, found] = linear_search(slot);
      assert(found && "Corrupted freelist pointer");

      m_freelist = read_next_free(slot);
      std::construct_at(slot, std::forward<Args>(args)...);
      m_freed[idx] = 0;
      --m_free_count;
      return {slot, idx};
    }

    size_t idx = m_array.len();
    T* ptr = m_array.emplace_back_and_get_ptr(std::forward<Args>(args)...);
    m_freed.push_back(uint8_t{0});
    return {ptr, idx};
  }

  template <typename... Args>
    requires std::constructible_from<T, Args&&...>
  [[nodiscard]] T* emplace(Args&&... args) noexcept {
    return emplace_with_index(std::forward<Args>(args)...).x;
  }

  [[nodiscard]] T pop(size_t index) noexcept {
    assert(!is_freed(index) && "Double free detected in FreelistArray::pop");
    T* item = &m_array[index];
    T result = std::move(*item);
    std::destroy_at(item);

    write_next_free(item, m_freelist);
    m_freelist = item;
    m_freed[index] = 1;
    ++m_free_count;
    return result;
  }

  void release(size_t index) noexcept {
    assert(!is_freed(index) && "Double free detected in FreelistArray::release");
    T* item = &m_array[index];
    std::destroy_at(item);

    write_next_free(item, m_freelist);
    m_freelist = item;
    m_freed[index] = 1;
    ++m_free_count;
  }

  [[nodiscard]] Pair<size_t, bool> linear_search(const T* ptr) const noexcept {
    size_t base = 0;

    for (size_t c = 0; c < Xar<T, Shift>::NUM_CHUNKS; ++c) {
      const T* chunk = m_array.chunks[c];
      if (chunk == nullptr) {
        break;
      }

      size_t chunk_cap = size_t{1} << (Shift + (c > 0 ? c : 1) - 1);
      uintptr_t ptr_addr = reinterpret_cast<uintptr_t>(ptr);
      uintptr_t start_addr = reinterpret_cast<uintptr_t>(chunk);
      uintptr_t end_addr = start_addr + (chunk_cap * sizeof(T));

      if (start_addr <= ptr_addr && ptr_addr < end_addr) {
        size_t offset = static_cast<size_t>(ptr_addr - start_addr) / sizeof(T);
        return {base + offset, true};
      }
      base += chunk_cap;
    }
    return {static_cast<size_t>(-1), false};
  }

  [[nodiscard]] T& operator[](size_t index) noexcept {
    assert(!is_freed(index));
    return m_array[index];
  }

  [[nodiscard]] const T& operator[](size_t index) const noexcept {
    assert(!is_freed(index));
    return m_array[index];
  }

  [[nodiscard]] T* get_ptr(size_t index) noexcept {
    assert(!is_freed(index));
    return &m_array[index];
  }

  [[nodiscard]] const T* get_ptr(size_t index) const noexcept {
    assert(!is_freed(index));
    return &m_array[index];
  }

  // Number of slots (live + freed). Use alive() for live elements.
  [[nodiscard]] size_t len() const noexcept {
    return m_array.len();
  }
  [[nodiscard]] size_t alive() const noexcept {
    return m_array.len() - m_free_count;
  }
  [[nodiscard]] size_t size() const noexcept {
    return m_array.len();
  }
  [[nodiscard]] size_t cap() const noexcept {
    return m_array.cap();
  }
  [[nodiscard]] bool empty() const noexcept {
    return alive() == 0;
  }

  // O(1) (was a walk of the whole free list, making iteration O(n * freed)).
  [[nodiscard]] bool is_freed(size_t index) const noexcept {
    return m_free_count != 0 && m_freed[index] != 0;
  }

  template <bool IsConst>
  class Iterator {
  public:
    using ArrayPtr = std::conditional_t<IsConst, const FreelistArray*, FreelistArray*>;
    using ElemRef = std::conditional_t<IsConst, const T&, T&>;

    Iterator(ArrayPtr arr, size_t idx) noexcept
        : m_arr(arr),
          m_idx(idx) {
      skip_freed();
    }

    Pair<ElemRef, size_t> operator*() const noexcept {
      return {m_arr->m_array[m_idx], m_idx};
    }

    Iterator& operator++() noexcept {
      ++m_idx;
      skip_freed();
      return *this;
    }

    bool operator==(const Iterator& other) const noexcept {
      return m_idx == other.m_idx && m_arr == other.m_arr;
    }

  private:
    void skip_freed() noexcept {
      while (m_idx < m_arr->m_array.len() && m_arr->is_freed(m_idx)) {
        ++m_idx;
      }
    }

    ArrayPtr m_arr;
    size_t m_idx;
  };

  [[nodiscard]] Iterator<false> begin() noexcept {
    return Iterator<false>(this, 0);
  }
  [[nodiscard]] Iterator<false> end() noexcept {
    return Iterator<false>(this, m_array.len());
  }
  [[nodiscard]] Iterator<true> begin() const noexcept {
    return Iterator<true>(this, 0);
  }
  [[nodiscard]] Iterator<true> end() const noexcept {
    return Iterator<true>(this, m_array.len());
  }

private:
  static T* read_next_free(const T* slot) noexcept {
    T* next = nullptr;
    std::memcpy(&next, static_cast<const void*>(slot), sizeof(next));
    return next;
  }

  static void write_next_free(T* slot, T* next) noexcept {
    std::memcpy(static_cast<void*>(slot), &next, sizeof(next));
  }

  Xar<T, Shift> m_array;
  Xar<uint8_t, Shift> m_freed;  // 1 = slot is on the free list
  T* m_freelist;
  size_t m_free_count = 0;
};
