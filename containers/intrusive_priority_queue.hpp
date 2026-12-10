#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <type_traits>
#include <utility>
#include "../memory/unique_node_ptr.hpp"

template <typename T>
struct PriorityNode {
  T* child = nullptr;
  T* next = nullptr;
  T* prev = nullptr;
};

template <typename T, typename Compare = std::less<T>>
  requires std::is_base_of_v<PriorityNode<T>, T>
class IntrusivePriorityQueue {
public:
  MemoryAllocator* alloc;
  T* root = nullptr;
  size_t count = 0;
  [[no_unique_address]] Compare comp{};

public:
  explicit IntrusivePriorityQueue(MemoryAllocator& alloc = heap_alloc) noexcept
      : alloc{&alloc} {}

  IntrusivePriorityQueue(const IntrusivePriorityQueue&) = delete;
  IntrusivePriorityQueue& operator=(const IntrusivePriorityQueue&) = delete;

  IntrusivePriorityQueue(IntrusivePriorityQueue&& other) noexcept
      : alloc{other.alloc},
        root{other.root},
        count{other.count},
        comp{std::move(other.comp)} {
    other.root = nullptr;
    other.count = 0;
  }

  IntrusivePriorityQueue& operator=(IntrusivePriorityQueue&& other) noexcept {
    if (this == &other) return *this;
    clear();
    alloc = other.alloc;
    root = other.root;
    count = other.count;
    comp = std::move(other.comp);
    other.root = nullptr;
    other.count = 0;
    return *this;
  }

  ~IntrusivePriorityQueue() noexcept {
    clear();
  }

  constexpr size_t size() const noexcept {
    return count;
  }
  constexpr bool empty() const noexcept {
    return count == 0;
  }

  void clear() noexcept {
    m_destroySubtree(root);
    root = nullptr;
    count = 0;
  }

  void pushNode(T* node) noexcept {
    node->child = nullptr;
    node->next = nullptr;
    node->prev = nullptr;
    root = m_meld(root, node);
    ++count;
  }

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  T* emplace(Args&&... args) noexcept {
    T* node = m_createNode(std::forward<Args>(args)...);
    if (!node) return nullptr;
    pushNode(node);
    return node;
  }

  T* peek() noexcept {
    return root;
  }
  const T* peek() const noexcept {
    return root;
  }

  UniqueNodePtr<T> pop() noexcept {
    if (!root) return {};
    T* top = root;
    root = m_mergePairs(top->child);
    if (root) root->prev = nullptr;
    top->child = nullptr;
    top->next = nullptr;
    top->prev = nullptr;
    --count;
    return UniqueNodePtr<T>{top, alloc};
  }

  UniqueNodePtr<T> remove(T* node) noexcept {
    if (!node) return {};
    if (node == root) return pop();

    m_detach(node);
    T* merged_children = m_mergePairs(node->child);
    root = m_meld(root, merged_children);

    node->child = nullptr;
    node->next = nullptr;
    node->prev = nullptr;
    --count;
    return UniqueNodePtr<T>{node, alloc};
  }

  void updatePriority(T* node) noexcept {
    if (!node) return;
    if (node == root) {
      T* merged_children = m_mergePairs(root->child);
      root->child = nullptr;
      root = m_meld(root, merged_children);
      return;
    }

    m_detach(node);
    T* merged_children = m_mergePairs(node->child);
    node->child = nullptr;
    root = m_meld(root, node);
    root = m_meld(root, merged_children);
  }

private:
  T* m_meld(T* a, T* b) noexcept {
    if (!a) return b;
    if (!b) return a;

    if (comp(*a, *b)) {
      std::swap(a, b);
    }

    b->prev = a;
    b->next = a->child;
    if (a->child) {
      a->child->prev = b;
    }
    a->child = b;
    a->prev = nullptr;
    return a;
  }

  T* m_mergePairs(T* first_child) noexcept {
    if (!first_child) return nullptr;
    first_child->prev = nullptr;
    if (!first_child->next) return first_child;

    T* tail_list = nullptr;
    T* curr = first_child;
    while (curr && curr->next) {
      T* a = curr;
      T* b = curr->next;
      curr = b->next;

      a->next = nullptr;
      b->next = nullptr;
      T* paired = m_meld(a, b);

      paired->prev = tail_list;
      tail_list = paired;
    }

    if (curr) {
      curr->next = nullptr;
      curr->prev = tail_list;
      tail_list = curr;
    }

    T* result = nullptr;
    while (tail_list) {
      T* prev_heap = tail_list->prev;
      tail_list->prev = nullptr;
      result = m_meld(result, tail_list);
      tail_list = prev_heap;
    }
    return result;
  }

  void m_detach(T* node) noexcept {
    if (node->prev->child == node) {
      node->prev->child = node->next;
    } else {
      node->prev->next = node->next;
    }
    if (node->next) {
      node->next->prev = node->prev;
    }
    node->prev = nullptr;
    node->next = nullptr;
  }

  void m_destroySubtree(T* node) noexcept {
    while (node) {
      T* child = node->child;
      T* next = node->next;
      node->~T();
      if (alloc->canAlwaysFree()) {
        alloc->free(node);
      }
      if (child) m_destroySubtree(child);
      node = next;
    }
  }

  template <typename... Args>
  T* m_createNode(Args&&... args) noexcept {
    if (sizeof(T) > alloc->getChunkSize()) {
      panic("Node size does not fit in a pool chunk");
    }
    void* mem = alloc->allocate(sizeof(T), alignof(T));
    if (!mem) panic("Allocator failed to allocate node");
    return new (mem) T(std::forward<Args>(args)...);
  }
};
