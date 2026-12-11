#pragma once

#include <concepts>
#include <cstddef>
#include <cstdio>
#include <type_traits>
#include <utility>
#include "../memory/heap_allocator.hpp"
#include "../memory/unique_node_ptr.hpp"

template <typename T>
struct DequeNode {
  T* prev = nullptr;
  T* next = nullptr;
};

template <typename T>
  requires std::is_base_of_v<DequeNode<T>, T>
class IntrusiveDeque {
public:
  MemoryAllocator* alloc;
  T* head = nullptr;
  T* tail = nullptr;
  size_t count = 0;

public:
  explicit IntrusiveDeque(MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc} {}

  IntrusiveDeque(const IntrusiveDeque&) = delete;
  IntrusiveDeque& operator=(const IntrusiveDeque&) = delete;

  IntrusiveDeque(IntrusiveDeque&& other) noexcept
      : alloc{other.alloc},
        head{other.head},
        tail{other.tail},
        count{other.count} {
    other.head = nullptr;
    other.tail = nullptr;
    other.count = 0;
  }

  IntrusiveDeque& operator=(IntrusiveDeque&& other) noexcept {
    if (this == &other) return *this;
    clear();
    alloc = other.alloc;
    head = other.head;
    tail = other.tail;
    count = other.count;
    other.head = nullptr;
    other.tail = nullptr;
    other.count = 0;
    return *this;
  }

  ~IntrusiveDeque() noexcept {
    clear();
  }

  constexpr size_t size() const noexcept {
    return count;
  }
  constexpr bool empty() const noexcept {
    return count == 0;
  }

  void clear() noexcept {
    T* curr = head;
    while (curr) {
      T* next_node = curr->next;
      curr->~T();
      if (alloc->canAlwaysFree()) {
        alloc->free(curr);
      }
      curr = next_node;
    }
    head = nullptr;
    tail = nullptr;
    count = 0;
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    T* curr = head;
    while (curr) {
      if (curr != head) std::printf(", ");
      printFn(*curr);
      curr = curr->next;
    }
    std::printf("]\n");
  }

  void pushBackNode(T* node) noexcept {
    node->prev = tail;
    node->next = nullptr;
    if (tail) {
      tail->next = node;
    } else {
      head = node;
    }
    tail = node;
    ++count;
  }

  void pushFrontNode(T* node) noexcept {
    node->prev = nullptr;
    node->next = head;
    if (head) {
      head->prev = node;
    } else {
      tail = node;
    }
    head = node;
    ++count;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T* emplaceBack(Args&&... args) noexcept {
    T* node = m_createNode(std::forward<Args>(args)...);
    if (!node) return nullptr;
    pushBackNode(node);
    return node;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T* emplaceFront(Args&&... args) noexcept {
    T* node = m_createNode(std::forward<Args>(args)...);
    if (!node) return nullptr;
    pushFrontNode(node);
    return node;
  }

  UniqueNodePtr<T> popFront() noexcept {
    if (!head) return {};
    T* node = head;
    head = node->next;
    if (head) {
      head->prev = nullptr;
    } else {
      tail = nullptr;
    }
    node->prev = nullptr;
    node->next = nullptr;
    --count;
    return UniqueNodePtr<T>{node, alloc};
  }

  UniqueNodePtr<T> popBack() noexcept {
    if (!tail) return {};
    T* node = tail;
    tail = node->prev;
    if (tail) {
      tail->next = nullptr;
    } else {
      head = nullptr;
    }
    node->prev = nullptr;
    node->next = nullptr;
    --count;
    return UniqueNodePtr<T>{node, alloc};
  }

  UniqueNodePtr<T> remove(T* node) noexcept {
    if (!node || (node != head && !node->prev)) return {};
    if (node->prev) {
      node->prev->next = node->next;
    } else {
      head = node->next;
    }
    if (node->next) {
      node->next->prev = node->prev;
    } else {
      tail = node->prev;
    }
    node->prev = nullptr;
    node->next = nullptr;
    --count;
    return UniqueNodePtr<T>{node, alloc};
  }

  // Range-for support: for (T& node : deque)
  struct Iterator {
    T* node;
    T& operator*() const noexcept { return *node; }
    T* operator->() const noexcept { return node; }
    Iterator& operator++() noexcept { node = node->next; return *this; }
    bool operator==(const Iterator&) const noexcept = default;
  };
  Iterator begin() const noexcept { return {head}; }
  Iterator end() const noexcept { return {nullptr}; }

  T* front() noexcept {
    return head;
  }
  const T* front() const noexcept {
    return head;
  }

  T* back() noexcept {
    return tail;
  }
  const T* back() const noexcept {
    return tail;
  }

private:
  template <typename... Args>
  T* m_createNode(Args&&... args) noexcept {
    return createNode<T>(*alloc, std::forward<Args>(args)...);
  }
};
