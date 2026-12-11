#pragma once

#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>

// *******************************************************
//                       UniquePtr
// *******************************************************

template <typename T>
class UniquePtr {
public:
  T* ptr = nullptr;

public:
  // Default is now empty. It used to `new T()`, which allocated on every
  // default-constructed member/array element and required T to be default
  // constructible. Use makeUnique<T>() to allocate.
  constexpr UniquePtr() noexcept = default;
  constexpr UniquePtr(std::nullptr_t) noexcept {}

  explicit UniquePtr(T* raw) noexcept
      : ptr{raw} {}

  ~UniquePtr() {
    delete ptr;
  }

  UniquePtr(const UniquePtr&) = delete;
  UniquePtr& operator=(const UniquePtr&) = delete;

  UniquePtr(UniquePtr&& other) noexcept
      : ptr{std::exchange(other.ptr, nullptr)} {}

  UniquePtr& operator=(UniquePtr&& other) noexcept {
    if (this != &other) reset(std::exchange(other.ptr, nullptr));
    return *this;
  }

  void reset(T* p = nullptr) noexcept {
    T* old = std::exchange(ptr, p);
    delete old;
  }

  [[nodiscard]] T* release() noexcept {
    return std::exchange(ptr, nullptr);
  }

  T* get() const noexcept {
    return ptr;
  }

  T& operator*() const noexcept {
    assert(ptr != nullptr);
    return *ptr;
  }

  T* operator->() const noexcept {
    return ptr;
  }

  explicit operator bool() const noexcept {
    return ptr != nullptr;
  }
};

template <typename T, typename... Args>
UniquePtr<T> makeUnique(Args&&... args) {
  return UniquePtr<T>(new T(std::forward<Args>(args)...));
}

// *******************************************************
//                  SharedPtr / WeakPtr
// *******************************************************

// `weak` counts WeakPtrs plus one for the whole group of strong owners;
// the block is deleted when it reaches zero.
struct ControlBlock {
  std::atomic<uint32_t> strong;
  std::atomic<uint32_t> weak;
  void (*deleter)(void*);
  void* object;
};

template <typename T>
class WeakPtr;

template <typename T>
class SharedPtr {
  friend class WeakPtr<T>;

public:
  T* ptr = nullptr;

private:
  ControlBlock* m_cb = nullptr;

  // adopts an already-incremented strong reference
  SharedPtr(T* p, ControlBlock* cb) noexcept
      : ptr{p},
        m_cb{cb} {}

public:
  constexpr SharedPtr() noexcept = default;
  constexpr SharedPtr(std::nullptr_t) noexcept {}

  explicit SharedPtr(T* raw)
      : ptr{raw} {
    if (raw) m_cb = new ControlBlock{1, 1, [](void* p) { delete static_cast<T*>(p); }, raw};
  }

  // NOTE: the old `template <typename... Args> explicit SharedPtr(Args&&...)`
  // was removed. For a non-const lvalue `SharedPtr<T> b(a);` it beat the copy
  // constructor (Args = SharedPtr&), so it tried `new T(a)` instead of
  // copying. Use makeShared<T>(args...) instead.

  ~SharedPtr() {
    m_release();
  }

  SharedPtr(const SharedPtr& other) noexcept
      : ptr{other.ptr},
        m_cb{other.m_cb} {
    if (m_cb) m_cb->strong.fetch_add(1, std::memory_order_relaxed);
  }

  SharedPtr& operator=(const SharedPtr& other) noexcept {
    SharedPtr(other).swap(*this);  // safe for self-assignment and aliasing
    return *this;
  }

  SharedPtr(SharedPtr&& other) noexcept
      : ptr{std::exchange(other.ptr, nullptr)},
        m_cb{std::exchange(other.m_cb, nullptr)} {}

  SharedPtr& operator=(SharedPtr&& other) noexcept {
    SharedPtr(std::move(other)).swap(*this);
    return *this;
  }

  void swap(SharedPtr& other) noexcept {
    std::swap(ptr, other.ptr);
    std::swap(m_cb, other.m_cb);
  }

  void reset() noexcept {
    SharedPtr().swap(*this);
  }

  // Strong references (what std::shared_ptr::use_count reports).
  uint32_t getStrongCount() const noexcept {
    return m_cb ? m_cb->strong.load(std::memory_order_relaxed) : 0;
  }

  // Number of live WeakPtrs (excludes the internal +1 held by strong owners).
  uint32_t getWeakCount() const noexcept {
    if (!m_cb) return 0;
    const uint32_t w = m_cb->weak.load(std::memory_order_relaxed);
    return m_cb->strong.load(std::memory_order_relaxed) > 0 ? w - 1 : w;
  }

  T* get() const noexcept {
    return ptr;
  }

  T& operator*() const noexcept {
    assert(ptr != nullptr);
    return *ptr;
  }

  T* operator->() const noexcept {
    return ptr;
  }

  explicit operator bool() const noexcept {
    return ptr != nullptr;
  }

  template <typename U, typename... Args>
  friend SharedPtr<U> makeShared(Args&&... args);

private:
  void m_release() noexcept {
    if (!m_cb) return;

    if (m_cb->strong.fetch_sub(1, std::memory_order_acq_rel) == 1) {
      m_cb->deleter(m_cb->object);
      if (m_cb->weak.fetch_sub(1, std::memory_order_acq_rel) == 1) delete m_cb;
    }
    m_cb = nullptr;
    ptr = nullptr;
  }
};

template <typename T, typename... Args>
SharedPtr<T> makeShared(Args&&... args) {
  T* obj = new T(std::forward<Args>(args)...);
  auto* cb = new ControlBlock{1, 1, [](void* p) { delete static_cast<T*>(p); }, obj};
  return SharedPtr<T>(obj, cb);
}

template <typename T>
class WeakPtr {
private:
  ControlBlock* m_cb = nullptr;

public:
  constexpr WeakPtr() noexcept = default;

  // implicit, like std::weak_ptr
  WeakPtr(const SharedPtr<T>& sp) noexcept
      : m_cb{sp.m_cb} {
    if (m_cb) m_cb->weak.fetch_add(1, std::memory_order_relaxed);
  }

  // Was `explicit` and there were no assignment operators: the implicitly
  // defaulted copy-assignment copied m_cb without a ref, so both destructors
  // decremented -> use-after-free / double delete.
  WeakPtr(const WeakPtr& other) noexcept
      : m_cb{other.m_cb} {
    if (m_cb) m_cb->weak.fetch_add(1, std::memory_order_relaxed);
  }

  WeakPtr(WeakPtr&& other) noexcept
      : m_cb{std::exchange(other.m_cb, nullptr)} {}

  WeakPtr& operator=(const WeakPtr& other) noexcept {
    WeakPtr(other).swap(*this);
    return *this;
  }

  WeakPtr& operator=(WeakPtr&& other) noexcept {
    WeakPtr(std::move(other)).swap(*this);
    return *this;
  }

  WeakPtr& operator=(const SharedPtr<T>& sp) noexcept {
    WeakPtr(sp).swap(*this);
    return *this;
  }

  ~WeakPtr() {
    if (m_cb && m_cb->weak.fetch_sub(1, std::memory_order_acq_rel) == 1) delete m_cb;
  }

  void swap(WeakPtr& other) noexcept {
    std::swap(m_cb, other.m_cb);
  }

  void reset() noexcept {
    WeakPtr().swap(*this);
  }

  // Never increments strong from 0. The old load-then-fetch_add let a racing
  // lock() "resurrect" an object that was already being deleted.
  SharedPtr<T> lock() const noexcept {
    if (!m_cb) return {};
    uint32_t count = m_cb->strong.load(std::memory_order_relaxed);
    do {
      if (count == 0) return {};
    } while (!m_cb->strong.compare_exchange_weak(count, count + 1, std::memory_order_acq_rel,
                                                 std::memory_order_relaxed));
    return SharedPtr<T>(static_cast<T*>(m_cb->object), m_cb);
  }

  bool expired() const noexcept {
    return !m_cb || m_cb->strong.load(std::memory_order_acquire) == 0;
  }

  uint32_t getStrongCount() const noexcept {
    return m_cb ? m_cb->strong.load(std::memory_order_relaxed) : 0;
  }

  uint32_t getWeakCount() const noexcept {
    if (!m_cb) return 0;
    const uint32_t w = m_cb->weak.load(std::memory_order_relaxed);
    return m_cb->strong.load(std::memory_order_relaxed) > 0 ? w - 1 : w;
  }
};

// *******************************************************
//                  RefCounted / IntrusivePtr
// *******************************************************

class RefCounted {
private:
  mutable std::atomic<uint32_t> m_refcount;

public:
  void add_ref() const noexcept {
    m_refcount.fetch_add(1, std::memory_order_relaxed);
  }

  void release_ref() const noexcept {
    if (m_refcount.fetch_sub(1, std::memory_order_acq_rel) == 1) {
      delete this;
    }
  }

  uint32_t ref_count() const noexcept {
    return m_refcount.load(std::memory_order_relaxed);
  }

protected:
  RefCounted() noexcept
      : m_refcount{0} {}
  virtual ~RefCounted() = default;

  // Copying a ref-counted object must not copy its count.
  RefCounted(const RefCounted&) noexcept
      : m_refcount{0} {}
  RefCounted& operator=(const RefCounted&) noexcept {
    return *this;
  }
};

template <typename T>
class IntrusivePtr {
private:
  T* m_ptr;

public:
  IntrusivePtr() noexcept
      : m_ptr{nullptr} {}

  explicit IntrusivePtr(T* p, bool add_ref = true)
      : m_ptr{p} {
    if (m_ptr && add_ref) m_ptr->add_ref();
  }

  IntrusivePtr(const IntrusivePtr& other) noexcept
      : m_ptr{other.m_ptr} {
    if (m_ptr) m_ptr->add_ref();
  }

  IntrusivePtr(IntrusivePtr&& other) noexcept
      : m_ptr{std::exchange(other.m_ptr, nullptr)} {}

  ~IntrusivePtr() {
    if (m_ptr) m_ptr->release_ref();
  }

  IntrusivePtr& operator=(const IntrusivePtr& other) noexcept {
    if (other.m_ptr) other.m_ptr->add_ref();
    if (m_ptr) m_ptr->release_ref();
    m_ptr = other.m_ptr;
    return *this;
  }

  IntrusivePtr& operator=(IntrusivePtr&& other) noexcept {
    if (this != &other) {
      T* old = std::exchange(m_ptr, std::exchange(other.m_ptr, nullptr));
      if (old) old->release_ref();
    }
    return *this;
  }

  void reset() noexcept {
    if (m_ptr) std::exchange(m_ptr, nullptr)->release_ref();
  }

  T* get() const noexcept {
    return m_ptr;
  }

  T& operator*() const noexcept {
    return *m_ptr;
  }

  T* operator->() const noexcept {
    return m_ptr;
  }

  explicit operator bool() const noexcept {
    return m_ptr != nullptr;
  }
};
