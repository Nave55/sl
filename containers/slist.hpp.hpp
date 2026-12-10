#pragma once

#include <concepts>
#include <cstddef>
#include <cstdio>
#include <utility>
#include "../memory/unique_node_ptr.hpp"

// 1. Mixin struct for user types to inherit from
struct SListNode {
  SListNode* next = nullptr;
};

template <typename T>
concept SListNodeType = std::derived_from<T, SListNode>;

// 2. Zero-allocation intrusive singly-linked list
template <SListNodeType T>
class SList {
public:
  T* head = nullptr;
  T* tail = nullptr;
  size_t count = 0;

  // Lightweight forward iterator for range-based `for` loops
  struct Iterator {
    T* curr = nullptr;

    T& operator*() const noexcept {
      return *curr;
    }
    T* operator->() const noexcept {
      return curr;
    }

    Iterator& operator++() noexcept {
      if (curr) curr = static_cast<T*>(curr->next);
      return *this;
    }

    Iterator operator++(int) noexcept {
      Iterator tmp = *this;
      ++(*this);
      return tmp;
    }

    bool operator==(const Iterator& other) const noexcept = default;
  };

  struct ConstIterator {
    const T* curr = nullptr;

    const T& operator*() const noexcept {
      return *curr;
    }
    const T* operator->() const noexcept {
      return curr;
    }

    ConstIterator& operator++() noexcept {
      if (curr) curr = static_cast<const T*>(curr->next);
      return *this;
    }

    ConstIterator operator++(int) noexcept {
      ConstIterator tmp = *this;
      ++(*this);
      return tmp;
    }

    bool operator==(const ConstIterator& other) const noexcept = default;
  };

  SList() noexcept = default;

  SList(const SList&) = delete;
  SList& operator=(const SList&) = delete;

  SList(SList&& other) noexcept
      : head{other.head},
        tail{other.tail},
        count{other.count} {
    other.head = nullptr;
    other.tail = nullptr;
    other.count = 0;
  }

  SList& operator=(SList&& other) noexcept {
    if (this == &other) return *this;
    head = other.head;
    tail = other.tail;
    count = other.count;
    other.head = nullptr;
    other.tail = nullptr;
    other.count = 0;
    return *this;
  }

  constexpr size_t size() const noexcept {
    return count;
  }
  constexpr bool empty() const noexcept {
    return count == 0;
  }

  Iterator begin() noexcept {
    return Iterator{head};
  }
  Iterator end() noexcept {
    return Iterator{nullptr};
  }
  ConstIterator begin() const noexcept {
    return ConstIterator{head};
  }
  ConstIterator end() const noexcept {
    return ConstIterator{nullptr};
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    T* curr = head;
    while (curr) {
      if (curr != head) std::printf(", ");
      printFn(*curr);
      curr = static_cast<T*>(curr->next);
    }
    std::printf("]\n");
  }

  // --- Insertion ---

  void pushFront(T* node) noexcept {
    node->next = head;
    head = node;
    if (!tail) tail = node;
    ++count;
  }

  void pushBack(T* node) noexcept {
    node->next = nullptr;
    if (tail) {
      tail->next = node;
    } else {
      head = node;
    }
    tail = node;
    ++count;
  }

  // O(1) insert immediately after `pos`
  void insertAfter(T* pos, T* node) noexcept {
    if (!pos) {
      pushFront(node);
      return;
    }
    node->next = pos->next;
    pos->next = node;
    if (tail == pos) {
      tail = node;
    }
    ++count;
  }

  // --- Removal ---

  T* popFront() noexcept {
    if (!head) return nullptr;
    T* node = head;
    head = static_cast<T*>(head->next);
    if (!head) tail = nullptr;
    node->next = nullptr;
    --count;
    return node;
  }

  // O(1) unlink of the node immediately following `pos`
  T* eraseAfter(T* pos) noexcept {
    if (!pos || !pos->next) return nullptr;
    T* target = static_cast<T*>(pos->next);
    pos->next = target->next;
    if (tail == target) {
      tail = pos;
    }
    target->next = nullptr;
    --count;
    return target;
  }

  // O(n) unlink of an arbitrary node
  T* remove(T* target) noexcept {
    if (!target || !head) return nullptr;
    if (head == target) return popFront();

    T* prev = head;
    while (prev->next && prev->next != target) {
      prev = static_cast<T*>(prev->next);
    }
    if (!prev->next) return nullptr;  // Not found in list

    return eraseAfter(prev);
  }

  // O(n) in-place reversal
  void reverse() noexcept {
    if (count <= 1) return;
    tail = head;
    T* prev = nullptr;
    T* curr = head;
    while (curr) {
      T* next_node = static_cast<T*>(curr->next);
      curr->next = prev;
      prev = curr;
      curr = next_node;
    }
    head = prev;
  }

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
};

template <SListNodeType T>
class AllocatedSList {
public:
  MemoryAllocator* alloc;
  SList<T> list;

  explicit AllocatedSList(MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc} {}

  AllocatedSList(const AllocatedSList&) = delete;
  AllocatedSList& operator=(const AllocatedSList&) = delete;

  AllocatedSList(AllocatedSList&& other) noexcept
      : alloc{other.alloc},
        list{std::move(other.list)} {}

  AllocatedSList& operator=(AllocatedSList&& other) noexcept {
    if (this == &other) return *this;
    clear();
    alloc = other.alloc;
    list = std::move(other.list);
    return *this;
  }

  ~AllocatedSList() noexcept {
    clear();
  }

  constexpr size_t size() const noexcept {
    return list.size();
  }
  constexpr bool empty() const noexcept {
    return list.empty();
  }

  auto begin() noexcept {
    return list.begin();
  }
  auto end() noexcept {
    return list.end();
  }
  auto begin() const noexcept {
    return list.begin();
  }
  auto end() const noexcept {
    return list.end();
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    list.print(printFn);
  }

  T* front() noexcept {
    return list.front();
  }
  const T* front() const noexcept {
    return list.front();
  }

  T* back() noexcept {
    return list.back();
  }
  const T* back() const noexcept {
    return list.back();
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T* emplaceFront(Args&&... args) noexcept {
    T* node = createNode<T>(*alloc, std::forward<Args>(args)...);
    list.pushFront(node);
    return node;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T* emplaceBack(Args&&... args) noexcept {
    T* node = createNode<T>(*alloc, std::forward<Args>(args)...);
    list.pushBack(node);
    return node;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T* emplaceAfter(T* pos, Args&&... args) noexcept {
    T* node = createNode<T>(*alloc, std::forward<Args>(args)...);
    list.insertAfter(pos, node);
    return node;
  }

  UniqueNodePtr<T> popFront() noexcept {
    return UniqueNodePtr<T>{list.popFront(), alloc};
  }

  UniqueNodePtr<T> eraseAfter(T* pos) noexcept {
    return UniqueNodePtr<T>{list.eraseAfter(pos), alloc};
  }

  UniqueNodePtr<T> remove(T* target) noexcept {
    return UniqueNodePtr<T>{list.remove(target), alloc};
  }

  void popFrontDiscard() noexcept {
    T* node = list.popFront();
    if (node) destroyNode(*alloc, node);
  }

  void clear() noexcept {
    while (!list.empty()) {
      popFrontDiscard();
    }
  }
};
