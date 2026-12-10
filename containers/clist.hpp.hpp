#pragma once

#include <concepts>
#include <cstddef>
#include <cstdio>
#include <utility>
#include "../memory/unique_node_ptr.hpp"

struct CListNode {
  CListNode* prev = nullptr;
  CListNode* next = nullptr;
};

template <typename T>
concept CListNodeType = std::derived_from<T, CListNode>;

template <CListNodeType T>
class CList {
public:
  T* head = nullptr;
  size_t count = 0;

  struct Iterator {
    T* curr = nullptr;
    size_t remaining = 0;

    T& operator*() const noexcept {
      return *curr;
    }
    T* operator->() const noexcept {
      return curr;
    }

    Iterator& operator++() noexcept {
      if (remaining > 0) {
        curr = static_cast<T*>(curr->next);
        --remaining;
        if (remaining == 0) curr = nullptr;
      }
      return *this;
    }

    Iterator operator++(int) noexcept {
      Iterator tmp = *this;
      ++(*this);
      return tmp;
    }

    bool operator==(const Iterator& other) const noexcept {
      return curr == other.curr && remaining == other.remaining;
    }
  };

  struct ConstIterator {
    const T* curr = nullptr;
    size_t remaining = 0;

    const T& operator*() const noexcept {
      return *curr;
    }
    const T* operator->() const noexcept {
      return curr;
    }

    ConstIterator& operator++() noexcept {
      if (remaining > 0) {
        curr = static_cast<const T*>(curr->next);
        --remaining;
        if (remaining == 0) curr = nullptr;
      }
      return *this;
    }

    ConstIterator operator++(int) noexcept {
      ConstIterator tmp = *this;
      ++(*this);
      return tmp;
    }

    bool operator==(const ConstIterator& other) const noexcept {
      return curr == other.curr && remaining == other.remaining;
    }
  };

  CList() noexcept = default;

  CList(const CList&) = delete;
  CList& operator=(const CList&) = delete;

  CList(CList&& other) noexcept
      : head{other.head},
        count{other.count} {
    other.head = nullptr;
    other.count = 0;
  }

  CList& operator=(CList&& other) noexcept {
    if (this == &other) return *this;
    head = other.head;
    count = other.count;
    other.head = nullptr;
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
    return Iterator{head, count};
  }
  Iterator end() noexcept {
    return Iterator{nullptr, 0};
  }
  ConstIterator begin() const noexcept {
    return ConstIterator{head, count};
  }
  ConstIterator end() const noexcept {
    return ConstIterator{nullptr, 0};
  }

  template <typename PrintFn>
  void print(PrintFn printFn) const noexcept {
    std::printf("[");
    const T* curr = head;
    for (size_t i = 0; i < count; ++i) {
      if (i > 0) std::printf(", ");
      printFn(*curr);
      curr = static_cast<const T*>(curr->next);
    }
    std::printf("]\n");
  }

  void rotateForward() noexcept {
    if (head) head = static_cast<T*>(head->next);
  }

  void rotateBackward() noexcept {
    if (head) head = static_cast<T*>(head->prev);
  }

  void pushBack(T* node) noexcept {
    if (!head) {
      node->next = node;
      node->prev = node;
      head = node;
    } else {
      CListNode* tail = head->prev;
      node->next = head;
      node->prev = tail;
      tail->next = node;
      head->prev = node;
    }
    ++count;
  }

  void pushFront(T* node) noexcept {
    pushBack(node);
    head = node;
  }

  void insertAfter(T* pos, T* node) noexcept {
    if (!pos || !head) {
      pushBack(node);
      return;
    }
    CListNode* next_node = pos->next;
    node->prev = pos;
    node->next = next_node;
    pos->next = node;
    next_node->prev = node;
    ++count;
  }

  void insertBefore(T* pos, T* node) noexcept {
    if (!pos || !head) {
      pushFront(node);
      return;
    }
    insertAfter(static_cast<T*>(pos->prev), node);
    if (pos == head) {
      head = node;
    }
  }

  T* popFront() noexcept {
    if (!head) return nullptr;
    return remove(head);
  }

  T* popBack() noexcept {
    if (!head) return nullptr;
    return remove(static_cast<T*>(head->prev));
  }

  T* remove(T* target) noexcept {
    if (!target || !target->next || !target->prev || !head) return nullptr;

    if (count == 1) {
      if (head != target) return nullptr;
      head = nullptr;
    } else {
      target->prev->next = target->next;
      target->next->prev = target->prev;
      if (head == target) {
        head = static_cast<T*>(target->next);
      }
    }

    target->prev = nullptr;
    target->next = nullptr;
    --count;
    return target;
  }

  T* front() noexcept {
    return head;
  }
  const T* front() const noexcept {
    return head;
  }

  T* back() noexcept {
    return head ? static_cast<T*>(head->prev) : nullptr;
  }
  const T* back() const noexcept {
    return head ? static_cast<const T*>(head->prev) : nullptr;
  }
};

template <CListNodeType T>
class AllocatedCList {
public:
  MemoryAllocator* alloc;
  CList<T> list;

  explicit AllocatedCList(MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc} {}

  AllocatedCList(const AllocatedCList&) = delete;
  AllocatedCList& operator=(const AllocatedCList&) = delete;

  AllocatedCList(AllocatedCList&& other) noexcept
      : alloc{other.alloc},
        list{std::move(other.list)} {}

  AllocatedCList& operator=(AllocatedCList&& other) noexcept {
    if (this == &other) return *this;
    clear();
    alloc = other.alloc;
    list = std::move(other.list);
    return *this;
  }

  ~AllocatedCList() noexcept {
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

  void rotateForward() noexcept {
    list.rotateForward();
  }
  void rotateBackward() noexcept {
    list.rotateBackward();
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
