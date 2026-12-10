#pragma once

#include <concepts>
#include <cstddef>
#include <cstdio>
#include <utility>
#include "../memory/unique_node_ptr.hpp"

struct DListNode {
  DListNode* prev = nullptr;
  DListNode* next = nullptr;
};

template <typename T>
concept DListNodeType = std::derived_from<T, DListNode>;

template <DListNodeType T>
class DList {
public:
  T* head = nullptr;
  T* tail = nullptr;
  size_t count = 0;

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

    Iterator& operator--() noexcept {
      if (curr) curr = static_cast<T*>(curr->prev);
      return *this;
    }

    Iterator operator--(int) noexcept {
      Iterator tmp = *this;
      --(*this);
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

    ConstIterator& operator--() noexcept {
      if (curr) curr = static_cast<const T*>(curr->prev);
      return *this;
    }

    ConstIterator operator--(int) noexcept {
      ConstIterator tmp = *this;
      --(*this);
      return tmp;
    }

    bool operator==(const ConstIterator& other) const noexcept = default;
  };

  struct ReverseIterator {
    T* curr = nullptr;

    T& operator*() const noexcept {
      return *curr;
    }
    T* operator->() const noexcept {
      return curr;
    }

    ReverseIterator& operator++() noexcept {
      if (curr) curr = static_cast<T*>(curr->prev);
      return *this;
    }

    ReverseIterator operator++(int) noexcept {
      ReverseIterator tmp = *this;
      ++(*this);
      return tmp;
    }

    bool operator==(const ReverseIterator& other) const noexcept = default;
  };

  struct ConstReverseIterator {
    const T* curr = nullptr;

    const T& operator*() const noexcept {
      return *curr;
    }
    const T* operator->() const noexcept {
      return curr;
    }

    ConstReverseIterator& operator++() noexcept {
      if (curr) curr = static_cast<const T*>(curr->prev);
      return *this;
    }

    ConstReverseIterator operator++(int) noexcept {
      ConstReverseIterator tmp = *this;
      ++(*this);
      return tmp;
    }

    bool operator==(const ConstReverseIterator& other) const noexcept = default;
  };

  DList() noexcept = default;

  DList(const DList&) = delete;
  DList& operator=(const DList&) = delete;

  DList(DList&& other) noexcept
      : head{other.head},
        tail{other.tail},
        count{other.count} {
    other.head = nullptr;
    other.tail = nullptr;
    other.count = 0;
  }

  DList& operator=(DList&& other) noexcept {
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

  ReverseIterator rbegin() noexcept {
    return ReverseIterator{tail};
  }
  ReverseIterator rend() noexcept {
    return ReverseIterator{nullptr};
  }
  ConstReverseIterator rbegin() const noexcept {
    return ConstReverseIterator{tail};
  }
  ConstReverseIterator rend() const noexcept {
    return ConstReverseIterator{nullptr};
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

  void pushFront(T* node) noexcept {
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

  void pushBack(T* node) noexcept {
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

  void insertAfter(T* pos, T* node) noexcept {
    if (!pos) {
      pushFront(node);
      return;
    }
    node->prev = pos;
    node->next = pos->next;
    if (pos->next) {
      pos->next->prev = node;
    } else {
      tail = node;
    }
    pos->next = node;
    ++count;
  }

  void insertBefore(T* pos, T* node) noexcept {
    if (!pos) {
      pushBack(node);
      return;
    }
    node->next = pos;
    node->prev = pos->prev;
    if (pos->prev) {
      pos->prev->next = node;
    } else {
      head = node;
    }
    pos->prev = node;
    ++count;
  }

  T* popFront() noexcept {
    if (!head) return nullptr;
    T* node = head;
    head = static_cast<T*>(head->next);
    if (head) {
      head->prev = nullptr;
    } else {
      tail = nullptr;
    }
    node->prev = nullptr;
    node->next = nullptr;
    --count;
    return node;
  }

  T* popBack() noexcept {
    if (!tail) return nullptr;
    T* node = tail;
    tail = static_cast<T*>(tail->prev);
    if (tail) {
      tail->next = nullptr;
    } else {
      head = nullptr;
    }
    node->prev = nullptr;
    node->next = nullptr;
    --count;
    return node;
  }

  T* remove(T* target) noexcept {
    if (!target || (target != head && !target->prev)) return nullptr;
    if (target->prev) {
      target->prev->next = target->next;
    } else {
      head = static_cast<T*>(target->next);
    }
    if (target->next) {
      target->next->prev = target->prev;
    } else {
      tail = static_cast<T*>(target->prev);
    }
    target->prev = nullptr;
    target->next = nullptr;
    --count;
    return target;
  }

  void reverse() noexcept {
    if (count <= 1) return;
    T* curr = head;
    while (curr) {
      T* next_node = static_cast<T*>(curr->next);
      curr->next = curr->prev;
      curr->prev = next_node;
      curr = next_node;
    }
    std::swap(head, tail);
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

template <DListNodeType T>
class AllocatedDList {
public:
  MemoryAllocator* alloc;
  DList<T> list;

  explicit AllocatedDList(MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc} {}

  AllocatedDList(const AllocatedDList&) = delete;
  AllocatedDList& operator=(const AllocatedDList&) = delete;

  AllocatedDList(AllocatedDList&& other) noexcept
      : alloc{other.alloc},
        list{std::move(other.list)} {}

  AllocatedDList& operator=(AllocatedDList&& other) noexcept {
    if (this == &other) return *this;
    clear();
    alloc = other.alloc;
    list = std::move(other.list);
    return *this;
  }

  ~AllocatedDList() noexcept {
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

  auto rbegin() noexcept {
    return list.rbegin();
  }
  auto rend() noexcept {
    return list.rend();
  }
  auto rbegin() const noexcept {
    return list.rbegin();
  }
  auto rend() const noexcept {
    return list.rend();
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

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T* emplaceBefore(T* pos, Args&&... args) noexcept {
    T* node = createNode<T>(*alloc, std::forward<Args>(args)...);
    list.insertBefore(pos, node);
    return node;
  }

  UniqueNodePtr<T> popFront() noexcept {
    return UniqueNodePtr<T>{list.popFront(), alloc};
  }

  UniqueNodePtr<T> popBack() noexcept {
    return UniqueNodePtr<T>{list.popBack(), alloc};
  }

  UniqueNodePtr<T> remove(T* target) noexcept {
    return UniqueNodePtr<T>{list.remove(target), alloc};
  }
  void popFrontDiscard() noexcept {
    T* node = list.popFront();
    if (node) destroyNode(*alloc, node);
  }
  void popBackDiscard() noexcept {
    T* node = list.popBack();
    if (node) destroyNode(*alloc, node);
  }
  void clear() noexcept {
    while (!list.empty()) {
      popFrontDiscard();
    }
  }
};
