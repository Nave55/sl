#pragma once

#include <concepts>
#include <cstddef>
#include <utility>
#include "../memory/unique_node_ptr.hpp"

struct IntrusiveQueueNode {
  IntrusiveQueueNode* next = nullptr;
};

template <typename T>
concept IntrusiveNodeType = std::derived_from<T, IntrusiveQueueNode>;

template <IntrusiveNodeType T>
class IntrusiveQueue {
public:
  T* head = nullptr;
  T* tail = nullptr;
  size_t count = 0;

  IntrusiveQueue() noexcept = default;

  IntrusiveQueue(const IntrusiveQueue&) = delete;
  IntrusiveQueue& operator=(const IntrusiveQueue&) = delete;

  IntrusiveQueue(IntrusiveQueue&& other) noexcept
      : head{other.head},
        tail{other.tail},
        count{other.count} {
    other.head = nullptr;
    other.tail = nullptr;
    other.count = 0;
  }

  IntrusiveQueue& operator=(IntrusiveQueue&& other) noexcept {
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

  T* popFront() noexcept {
    if (!head) return nullptr;
    T* node = head;
    head = static_cast<T*>(head->next);
    if (!head) tail = nullptr;
    node->next = nullptr;
    --count;
    return node;
  }

  T* peek() noexcept {
    return head;
  }
  const T* peek() const noexcept {
    return head;
  }

  T* back() noexcept {
    return tail;
  }
  const T* back() const noexcept {
    return tail;
  }
};

template <IntrusiveNodeType T>
class AllocatedIntrusiveQueue {
public:
  MemoryAllocator* alloc;
  IntrusiveQueue<T> list;

  explicit AllocatedIntrusiveQueue(MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc} {}

  AllocatedIntrusiveQueue(const AllocatedIntrusiveQueue&) = delete;
  AllocatedIntrusiveQueue& operator=(const AllocatedIntrusiveQueue&) = delete;

  AllocatedIntrusiveQueue(AllocatedIntrusiveQueue&& other) noexcept
      : alloc{other.alloc},
        list{std::move(other.list)} {}

  AllocatedIntrusiveQueue& operator=(AllocatedIntrusiveQueue&& other) noexcept {
    if (this == &other) return *this;
    clear();
    alloc = other.alloc;
    list = std::move(other.list);
    return *this;
  }

  ~AllocatedIntrusiveQueue() noexcept {
    clear();
  }

  constexpr size_t size() const noexcept {
    return list.size();
  }
  constexpr bool empty() const noexcept {
    return list.empty();
  }

  T* peek() noexcept {
    return list.peek();
  }
  const T* peek() const noexcept {
    return list.peek();
  }

  T* back() noexcept {
    return list.back();
  }
  const T* back() const noexcept {
    return list.back();
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T* emplaceBack(Args&&... args) noexcept {
    T* node = createNode<T>(*alloc, std::forward<Args>(args)...);
    list.pushBack(node);
    return node;
  }

  UniqueNodePtr<T> popFront() noexcept {
    return UniqueNodePtr<T>{list.popFront(), alloc};
  }

  void pop() noexcept {
    T* node = list.popFront();
    if (node) destroyNode(*alloc, node);
  }

  void clear() noexcept {
    while (!list.empty()) {
      pop();
    }
  }
};
