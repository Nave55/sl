#pragma once

#include <algorithm>
#include <bit>
#include <cstdio>
#include <optional>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <utility>
#include "pair.hpp"
#include "vector.hpp"

template <typename K, typename V, typename Hash = std::hash<K>, typename KeyEq = std::equal_to<K>>
class HashMap {
public:
  struct Iterator;
  struct ConstIterator;

  static constexpr size_t kDefaultSlabNodes = 32;
  static constexpr size_t kDefaultBuckets = 64;
  static constexpr size_t kMaxAutoSlabNodes = 4096;

  size_t len = 0;
  size_t cap = 0;
  size_t slab_bytes = 0;
  size_t slab_size = kDefaultSlabNodes;
  size_t bucket_amt = kDefaultBuckets;

private:
  struct m_Node {
    size_t hash;
    K key;
    V value;
    m_Node* next = nullptr;

    template <typename KK, typename VV>
    m_Node(size_t h, KK&& k, VV&& v) noexcept
        : hash(h),
          key(std::forward<KK>(k)),
          value(std::forward<VV>(v)),
          next(nullptr) {}
  };

  Hash m_hash = Hash{};
  KeyEq m_eq = KeyEq{};
  m_Node* m_free = nullptr;
  MemoryAllocator* m_alloc = nullptr;
  m_Node** m_buckets = nullptr;
  Vector<void*> m_slabs;

public:
  explicit HashMap(MemoryAllocator& alloc) noexcept
      : HashMap(kDefaultSlabNodes, 4, kDefaultBuckets, alloc) {}

  explicit HashMap(size_t initial_slab_size = kDefaultSlabNodes, size_t initial_slabs = 4,
                   size_t initial_buckets = kDefaultBuckets,
                   MemoryAllocator& alloc = heap_alloc) noexcept
      : cap(0),
        slab_bytes(0),
        slab_size(initial_slab_size == 0 ? 1 : initial_slab_size),
        bucket_amt(m_nextPow2(initial_buckets)),
        m_alloc(&alloc),
        m_buckets(m_allocBuckets(bucket_amt)),
        m_slabs(0, initial_slabs == 0 ? 1 : initial_slabs, alloc) {
    m_validateNodeLayout();
    slab_bytes = slab_size * sizeof(m_Node);
  }

  HashMap(std::initializer_list<Pair<K, V>> init, size_t initial_buckets = kDefaultBuckets,
          MemoryAllocator& alloc = heap_alloc) noexcept
      : HashMap(kDefaultSlabNodes, 4, initial_buckets, alloc) {
    for (const auto& [k, v] : init) insert(k, v);
  }

  HashMap(std::initializer_list<Pair<K, V>> init, size_t initial_slab_size,
          size_t initial_slabs = 4, size_t initial_buckets = kDefaultBuckets,
          MemoryAllocator& alloc = heap_alloc) noexcept
      : HashMap(initial_slab_size, initial_slabs, initial_buckets, alloc) {
    for (const auto& [k, v] : init) insert(k, v);
  }

  ~HashMap() noexcept {
    clear();
    m_releaseStorage();
  }

  HashMap(const HashMap& other) noexcept
      : len(0),
        cap(0),
        slab_bytes(other.slab_bytes),
        slab_size(other.slab_size),
        bucket_amt(other.bucket_amt),
        m_hash(other.m_hash),
        m_eq(other.m_eq),
        m_free(nullptr),
        m_alloc(other.m_alloc),
        m_buckets(m_alloc ? m_allocBuckets(other.bucket_amt) : nullptr),
        m_slabs(0, other.m_slabs.cap > 0 ? other.m_slabs.cap : 1,
                other.m_alloc ? *other.m_alloc : heap_alloc) {
    if (!m_alloc) return;
    m_validateNodeLayout();

    for (const auto& [k, v] : other) {
      insert(k, v);
    }
  }

  HashMap& operator=(const HashMap& other) noexcept {
    if (this == &other) return *this;
    HashMap copy(other);
    *this = std::move(copy);
    return *this;
  }

  HashMap(HashMap&& other) noexcept
      : len(other.len),
        cap(other.cap),
        slab_bytes(other.slab_bytes),
        slab_size(other.slab_size),
        bucket_amt(other.bucket_amt),
        m_hash(std::move(other.m_hash)),
        m_eq(std::move(other.m_eq)),
        m_free(other.m_free),
        m_alloc(other.m_alloc),
        m_buckets(other.m_buckets),
        m_slabs(std::move(other.m_slabs)) {
    other.len = 0;
    other.cap = 0;
    other.slab_bytes = 0;
    other.bucket_amt = 0;
    other.m_free = nullptr;
    other.m_buckets = nullptr;  // keeps m_alloc so the moved-from object is reusable
    other.slab_size = kDefaultSlabNodes;
  }

  HashMap& operator=(HashMap&& other) noexcept {
    if (this == &other) return *this;

    clear();
    m_releaseStorage();

    len = other.len;
    cap = other.cap;
    slab_bytes = other.slab_bytes;
    slab_size = other.slab_size;
    bucket_amt = other.bucket_amt;
    m_hash = std::move(other.m_hash);
    m_eq = std::move(other.m_eq);
    m_free = other.m_free;
    m_alloc = other.m_alloc;
    m_buckets = other.m_buckets;
    m_slabs = std::move(other.m_slabs);

    other.len = 0;
    other.cap = 0;
    other.slab_bytes = 0;
    other.bucket_amt = 0;
    other.m_free = nullptr;
    other.m_buckets = nullptr;
    other.slab_size = kDefaultSlabNodes;

    return *this;
  }

  [[nodiscard]] bool operator==(const HashMap& other) const noexcept {
    if (len != other.len) return false;

    for (const auto& [k, v] : other) {
      const V* found = find(k);
      if (!found || !(*found == v)) return false;
    }
    return true;
  }

  [[nodiscard]] V* operator[](const K& key) noexcept {
    return find(key);
  }

  [[nodiscard]] const V* operator[](const K& key) const noexcept {
    return find(key);
  }

  [[nodiscard]] std::optional<V&> at(const K& key) noexcept {
    V* val = find(key);
    if (!val) return std::nullopt;
    return *val;
  }

  [[nodiscard]] std::optional<const V&> at(const K& key) const noexcept {
    const V* val = find(key);
    if (!val) return std::nullopt;
    return *val;
  }

  V& atOrInsert(const K& key) noexcept {
    return m_insertOrAssign(key, V{}, /*overwrite=*/false);
  }

  template <typename KK, typename VV>
  void insert(KK&& key, VV&& value) noexcept {
    m_insertOrAssign(std::forward<KK>(key), std::forward<VV>(value), /*overwrite=*/true);
  }

  bool erase(const K& key) noexcept {
    if (!m_buckets || bucket_amt == 0) return false;

    const size_t h = m_hashKey(key);
    const size_t idx = m_bucketIndex(h, bucket_amt);

    m_Node* prev = nullptr;
    m_Node* curr = m_buckets[idx];
    while (curr) {
      if (curr->hash == h && m_eq(curr->key, key)) {
        if (prev)
          prev->next = curr->next;
        else
          m_buckets[idx] = curr->next;

        curr->~m_Node();
        m_freeNode(curr);
        --len;
        return true;
      }
      prev = curr;
      curr = curr->next;
    }
    return false;
  }

  [[nodiscard]] V* find(const K& key) noexcept {
    if (!m_buckets || bucket_amt == 0) return nullptr;

    const size_t h = m_hashKey(key);
    const size_t idx = m_bucketIndex(h, bucket_amt);

    m_Node* n = m_buckets[idx];
    while (n) {
      if (n->hash == h && m_eq(n->key, key)) return &n->value;
      n = n->next;
    }
    return nullptr;
  }

  [[nodiscard]] const V* find(const K& key) const noexcept {
    if (!m_buckets || bucket_amt == 0) return nullptr;

    const size_t h = m_hashKey(key);
    const size_t idx = m_bucketIndex(h, bucket_amt);

    const m_Node* n = m_buckets[idx];
    while (n) {
      if (n->hash == h && m_eq(n->key, key)) return &n->value;
      n = n->next;
    }
    return nullptr;
  }

  [[nodiscard]] bool contains(const K& key) const noexcept {
    return find(key) != nullptr;
  }

  void clear() noexcept {
    if (!m_buckets) {
      len = 0;
      return;
    }

    for (size_t i = 0; i < bucket_amt; ++i) {
      m_Node* n = m_buckets[i];
      m_buckets[i] = nullptr;
      while (n) {
        m_Node* next = n->next;
        n->~m_Node();
        m_freeNode(n);
        n = next;
      }
    }
    len = 0;
  }

  void rehash(size_t new_cap) noexcept {
    if (!m_alloc) return;

    const size_t target = m_nextPow2(new_cap);
    if (target == bucket_amt && m_buckets) return;

    m_Node** new_buckets = m_allocBuckets(target);
    for (size_t i = 0; m_buckets && i < bucket_amt; ++i) {
      m_Node* n = m_buckets[i];
      while (n) {
        m_Node* next = n->next;
        const size_t idx = m_bucketIndex(n->hash, target);
        n->next = new_buckets[idx];
        new_buckets[idx] = n;
        n = next;
      }
    }

    if (m_buckets && m_alloc->canAlwaysFree()) {
      m_alloc->free(m_buckets);
    }
    m_buckets = new_buckets;
    bucket_amt = target;
  }

  [[nodiscard]] size_t size() const noexcept {
    return len;
  }

  [[nodiscard]] size_t slabAmt() const noexcept {
    return m_slabs.len;
  }

  [[nodiscard]] size_t remainingCapacity() const noexcept {
    return cap >= len ? cap - len : 0;
  }

  template <typename PrintKey, typename PrintVal>
  void print(PrintKey printKey, PrintVal printVal) const noexcept {
    std::printf("HashMap {\n");
    for (const auto& [k, v] : *this) {
      std::printf("  ");
      printKey(k);
      std::printf(" => ");
      printVal(v);
      std::printf("\n");
    }
    std::printf("}\n");
  }

  void printInfo() const noexcept {
    std::printf("Slabs: %zu\n", m_slabs.len);
    std::printf("Slab Size: %zu\n", slab_size);
    std::printf("Bucket Amt: %zu\n", bucket_amt);
    std::printf("Capacity: %zu (Used: %zu)\n", cap, len);
  }

  struct ConstIterator {
    using iterator_category = std::forward_iterator_tag;
    using iterator_concept = std::forward_iterator_tag;
    using difference_type = std::ptrdiff_t;
    using value_type = Pair<const K&, const V&>;
    using pointer = void;
    using reference = Pair<const K&, const V&>;

    const HashMap* map = nullptr;
    size_t bucket = 0;
    const m_Node* node = nullptr;

    ConstIterator() noexcept = default;
    ConstIterator(const HashMap* m, size_t b, const m_Node* n) noexcept
        : map(m),
          bucket(b),
          node(n) {}

    reference operator*() const noexcept {
      return reference(node->key, node->value);
    }

    const m_Node* operator->() const noexcept {
      return node;
    }

    ConstIterator& operator++() noexcept {
      if (node) node = node->next;
      while (!node && map && ++bucket < map->bucket_amt) {
        node = map->m_buckets[bucket];
      }
      return *this;
    }

    ConstIterator operator++(int) noexcept {
      ConstIterator tmp = *this;
      ++(*this);
      return tmp;
    }

    [[nodiscard]] bool operator==(const ConstIterator& other) const noexcept = default;
  };

  struct Iterator {
    using iterator_category = std::forward_iterator_tag;
    using iterator_concept = std::forward_iterator_tag;
    using difference_type = std::ptrdiff_t;
    using value_type = Pair<const K&, V&>;
    using pointer = void;
    using reference = Pair<const K&, V&>;

    HashMap* map = nullptr;
    size_t bucket = 0;
    m_Node* node = nullptr;

    Iterator() noexcept = default;
    Iterator(HashMap* m, size_t b, m_Node* n) noexcept
        : map(m),
          bucket(b),
          node(n) {}

    [[nodiscard]] operator ConstIterator() const noexcept {
      return ConstIterator(map, bucket, node);
    }

    reference operator*() const noexcept {
      return reference(node->key, node->value);
    }

    m_Node* operator->() const noexcept {
      return node;
    }

    Iterator& operator++() noexcept {
      if (node) node = node->next;
      while (!node && map && ++bucket < map->bucket_amt) {
        node = map->m_buckets[bucket];
      }
      return *this;
    }

    Iterator operator++(int) noexcept {
      Iterator tmp = *this;
      ++(*this);
      return tmp;
    }

    [[nodiscard]] bool operator==(const Iterator& other) const noexcept = default;

    [[nodiscard]] bool operator==(const ConstIterator& other) const noexcept {
      return static_cast<ConstIterator>(*this) == other;
    }
  };

  [[nodiscard]] Iterator begin() noexcept {
    if (!m_buckets) return end();
    for (size_t i = 0; i < bucket_amt; ++i) {
      if (m_buckets[i]) return Iterator(this, i, m_buckets[i]);
    }
    return end();
  }

  [[nodiscard]] Iterator end() noexcept {
    return Iterator(this, bucket_amt, nullptr);
  }

  [[nodiscard]] ConstIterator begin() const noexcept {
    return cbegin();
  }

  [[nodiscard]] ConstIterator end() const noexcept {
    return cend();
  }

  [[nodiscard]] ConstIterator cbegin() const noexcept {
    if (!m_buckets) return cend();
    for (size_t i = 0; i < bucket_amt; ++i) {
      if (m_buckets[i]) return ConstIterator(this, i, m_buckets[i]);
    }
    return cend();
  }

  [[nodiscard]] ConstIterator cend() const noexcept {
    return ConstIterator(this, bucket_amt, nullptr);
  }

private:
  void m_validateNodeLayout() const noexcept {}

  m_Node** m_allocBuckets(size_t count) const noexcept {
    m_Node** buckets =
        static_cast<m_Node**>(m_alloc->allocate(sizeof(m_Node*) * count, alignof(m_Node*)));
    if (!buckets) panic("HashMap: bucket allocation failed");
    for (size_t i = 0; i < count; ++i) buckets[i] = nullptr;
    return buckets;
  }

  void m_releaseStorage() noexcept {
    if (!m_alloc || !m_alloc->canAlwaysFree()) return;

    if (m_buckets) {
      m_alloc->free(m_buckets);
      m_buckets = nullptr;
    }

    for (size_t i = 0; i < m_slabs.len; ++i) {
      auto slab = m_slabs.at(i);
      if (slab.has_value()) {
        m_alloc->free(static_cast<void*>(slab.value()));
      }
    }
    m_slabs.clear();
    m_free = nullptr;
    cap = 0;
  }

  [[nodiscard]] static constexpr size_t m_bucketIndex(size_t h, size_t buckets) noexcept {
    return h & (buckets - 1);
  }

  [[nodiscard]] size_t m_hashKey(const K& key) const noexcept {
    return m_mixHash(m_hash(key));
  }

  [[nodiscard]] static constexpr size_t m_nextPow2(size_t x) noexcept {
    if (x <= 1) return 1;
    return std::bit_ceil(x);
  }

  [[nodiscard]] static constexpr size_t m_mixHash(size_t h) noexcept {
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    h *= 0xc4ceb9fe1a85ec53ULL;
    h ^= h >> 33;
    return h;
  }

  [[nodiscard]] bool m_needsRehash() const noexcept {
    return bucket_amt > 0 && len > (bucket_amt * 3) / 4;
  }

  template <typename KK, typename VV>
  V& m_insertOrAssign(KK&& key, VV&& value, bool overwrite) noexcept {
    if (!m_buckets) {
      bucket_amt = kDefaultBuckets;
      m_buckets = m_allocBuckets(bucket_amt);
    }

    if (m_needsRehash()) {
      rehash(bucket_amt * 2);
    }

    const size_t h = m_hashKey(key);
    const size_t idx = m_bucketIndex(h, bucket_amt);

    m_Node* n = m_buckets[idx];
    while (n) {
      if (n->hash == h && m_eq(n->key, key)) {
        if (overwrite) {
          n->value = std::forward<VV>(value);
        }
        return n->value;
      }
      n = n->next;
    }

    m_Node* new_node = m_allocNode(h, std::forward<KK>(key), std::forward<VV>(value));
    new_node->next = m_buckets[idx];
    m_buckets[idx] = new_node;
    ++len;
    return new_node->value;
  }

  template <typename KK, typename VV>
  m_Node* m_allocNode(size_t h, KK&& key, VV&& value) noexcept {
    if (!m_free) m_allocSlab();

    m_Node* n = m_free;
    m_free = m_free->next;
    new (n) m_Node(h, std::forward<KK>(key), std::forward<VV>(value));
    n->next = nullptr;
    return n;
  }

  void m_freeNode(m_Node* n) noexcept {
    if (!n) return;
    n->next = m_free;
    m_free = n;
  }

  void m_allocSlab() noexcept {
    const size_t node_size = sizeof(m_Node);

    size_t nodes = (len < 128) ? slab_size : (len / 4);
    nodes = std::max(nodes, slab_size);
    nodes = std::min(nodes, kMaxAutoSlabNodes);

    if (m_alloc->getType() == AllocType::Pool) {
      const size_t chunk = m_alloc->getChunkSize();
      const size_t max_nodes = chunk / node_size;
      if (max_nodes == 0) {
        panic("HashMap::m_allocSlab: Pool chunk too small for Node");
      }
      nodes = std::min(nodes, max_nodes);
    }

    slab_size = nodes;
    slab_bytes = nodes * node_size;

    void* raw = m_alloc->allocate(slab_bytes, alignof(m_Node));
    if (!raw) panic("HashMap::m_allocSlab: allocator failed");

    m_slabs.pushBack(raw);
    cap += nodes;

    m_Node* base = static_cast<m_Node*>(raw);
    for (size_t i = 0; i < nodes; ++i) {
      base[i].next = m_free;
      m_free = &base[i];
    }
  }
};
