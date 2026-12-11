// Build: see tests/build.sh. Uses test-only stubs for pair.hpp, concepts.hpp and
// (on pre-C++26 compilers) std::optional<T&>.
#include "stubs/optional_ref_shim.hpp"

#include "../memory/allocators.hpp"
#include "../memory/buddy_allocator.hpp"
#include "../memory/free_list_allocator.hpp"
#include "../memory/smart_pointers.hpp"
#include "../memory/tlsf_allocator.hpp"
#include "../memory/unique_node_ptr.hpp"

#include "../containers/free_list.hpp"
#include "../containers/handle_map.hpp"
#include "../containers/hash_map.hpp"
#include "../containers/hash_set.hpp"
#include "../containers/intrusive_dequeue.hpp"
#include "../containers/intrusive_priority_queue.hpp"
#include "../containers/intrusive_queue.hpp"
#include "../containers/priority_queue.hpp"
#include "../containers/static_handle_map.hpp"
#include "../containers/string.hpp"
#include "../containers/tuple.hpp"
#include "../containers/vector.hpp"
#include "../containers/xar.hpp"
#include "../containers/clist.hpp"
#include "../containers/dequeue.hpp"
#include "../containers/dlist.hpp"
#include "../containers/fixed_dequeue.hpp"
#include "../containers/fixed_priority_queue.hpp"
#include "../containers/fixed_queue.hpp"
#include "../containers/fixed_vector.hpp"
#include "../containers/queue.hpp"
#include "../containers/slist.hpp"
#include "../containers/str.hpp"
#include "../containers/vec.hpp"

#include <cstdio>
#include <random>
#include <vector>

HeapAllocator heap_alloc;

static int g_fail = 0;
#define CHECK(c)                                                         \
  do {                                                                   \
    if (!(c)) {                                                          \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
      ++g_fail;                                                          \
    }                                                                    \
  } while (0)

// ---------------------------------------------------------------- allocator fuzz
struct Live {
  unsigned char* p;
  size_t size;
  size_t align;
  unsigned char tag;
};

template <typename A>
static void fuzzAllocator(const char* name, A& a, int iters, size_t max_size, bool check_each,
                          uint32_t seed) {
  std::mt19937 rng(seed);
  std::vector<Live> live;
  size_t ok_allocs = 0, failed = 0;
  auto fill = [](Live& l) { std::memset(l.p, l.tag, l.size); };
  auto verify = [&](const Live& l) {
    for (size_t i = 0; i < l.size; ++i)
      if (l.p[i] != l.tag) {
        std::fprintf(stderr, "%s: corruption at %p+%zu\n", name, (void*)l.p, i);
        ++g_fail;
        return;
      }
  };

  for (int it = 0; it < iters; ++it) {
    int op = rng() % 10;
    if (op < 5 || live.empty()) {
      size_t size = 1 + rng() % (rng() % 8 == 0 ? max_size : 256);
      size_t align = size_t{1} << (rng() % 8);  // 1..128
      auto* p = static_cast<unsigned char*>(a.allocate(size, align));
      if (!p) {
        ++failed;
        continue;
      }
      ++ok_allocs;
      CHECK(reinterpret_cast<uintptr_t>(p) % align == 0);
      for (size_t i = 0; i < size; ++i)
        if (p[i] != 0) {
          CHECK(!"allocate did not zero");
          break;
        }
      Live l{p, size, align, static_cast<unsigned char>(rng())};
      fill(l);
      live.push_back(l);
    } else if (op < 8) {
      size_t i = rng() % live.size();
      verify(live[i]);
      a.free(live[i].p);
      live[i] = live.back();
      live.pop_back();
    } else {
      size_t i = rng() % live.size();
      Live& l = live[i];
      verify(l);
      size_t ns = 1 + rng() % (rng() % 4 == 0 ? max_size : 512);
      auto* np = static_cast<unsigned char*>(a.resize(l.p, l.size, ns, l.align));
      if (!np) {
        ++failed;
        continue;  // old block still valid
      }
      CHECK(reinterpret_cast<uintptr_t>(np) % l.align == 0);
      size_t keep = l.size < ns ? l.size : ns;
      for (size_t k = 0; k < keep; ++k)
        if (np[k] != l.tag) {
          CHECK(!"resize lost data");
          break;
        }
      for (size_t k = keep; k < ns; ++k)
        if (np[k] != 0) {
          CHECK(!"resize growth not zeroed");
          break;
        }
      l.p = np;
      l.size = ns;
      fill(l);
    }
    if (check_each && !a.checkIntegrity()) {
      std::fprintf(stderr, "%s: integrity failure at iter %d\n", name, it);
      ++g_fail;
      return;
    }
  }
  for (auto& l : live) {
    verify(l);
    a.free(l.p);
  }
  CHECK(a.checkIntegrity());
  std::printf("  %-28s %7zu allocs ok, %6zu refused (OOM)\n", name, ok_allocs, failed);
}

static void testAllocators() {
  std::printf("allocators:\n");
  {
    TlsfAllocator t(256 * KB);
    fuzzAllocator("TLSF fixed 256K", t, 60000, 8 * KB, true, 1);
    auto s = t.stats();
    CHECK(s.used_blocks == 0 && s.free_blocks == 1);  // fully coalesced again
  }
  {
    TlsfAllocator t(64 * KB, 64 * KB);  // growable
    fuzzAllocator("TLSF growing 64K", t, 60000, 200 * KB, true, 2);
    CHECK(t.stats().pools > 1);
    void* big = t.allocate(3 * MB, 16);  // bigger than grow size: gets its own pool
    CHECK(big != nullptr);
    t.free(big);
    CHECK(t.checkIntegrity());
    t.freeAll();
    CHECK(t.checkIntegrity());
  }
  {
    alignas(16) static unsigned char buf[100 * KB];
    TlsfAllocator t(buf, sizeof(buf));
    t.zero_memory = false;
    void* p = t.allocate(200 * KB);
    CHECK(p == nullptr);  // fixed buffer never grows
    t.zero_memory = true;
    fuzzAllocator("TLSF user buffer", t, 30000, 4 * KB, true, 3);
    // oversized resize must fail cleanly (C/Odin version underflowed here)
    void* q = t.allocate(64);
    CHECK(t.resize(q, 64, SIZE_MAX / 2, 8) == nullptr);
    t.free(q);
    CHECK(t.checkIntegrity());
  }
  {
    FreeListAllocator f(256 * KB);
    fuzzAllocator("FreeList first-fit", f, 40000, 8 * KB, true, 4);
    CHECK(f.freeBlockCount() == 1 && f.getUsed() == 0);
  }
  {
    FreeListAllocator f(256 * KB, FreeListAllocator::Policy::BestFit);
    fuzzAllocator("FreeList best-fit", f, 40000, 8 * KB, true, 5);
    CHECK(f.freeBlockCount() == 1 && f.getUsed() == 0);
  }
  {
    BuddyAllocator b(256 * KB);
    fuzzAllocator("Buddy 256K", b, 60000, 16 * KB, true, 6);
    CHECK(b.getUsed() == 0);
  }
  {
    BuddyAllocator b(1 * MB, 64);
    fuzzAllocator("Buddy 1M / 64B min", b, 60000, 64 * KB, true, 7);
    void* big = b.allocate(512 * KB, 256);
    CHECK(big && reinterpret_cast<uintptr_t>(big) % 256 == 0);
    b.free(big);
    CHECK(b.checkIntegrity() && b.getUsed() == 0);
  }
  {
    // old allocators: arena alignment > 128 used to be clamped
    ArenaAllocator a(64 * KB);
    void* p = a.allocate(10, 1);
    void* q = a.allocate(10, 4096);
    CHECK(reinterpret_cast<uintptr_t>(q) % 4096 == 0);
    (void)p;
    StackAllocator s(4 * KB);
    void* x = s.allocate(3, 1);  // header must still be aligned (UBSan would flag)
    void* y = s.allocate(5, 1);
    s.free(y);
    s.free(x);
    CHECK(s.getUsed() == 0);
    PoolAllocator pool(4 * KB, 64, 64);  // over-aligned pool: delete must match
    void* c = pool.allocate(64, 64);
    CHECK(c && reinterpret_cast<uintptr_t>(c) % 64 == 0);
    CHECK(pool.allocate(65, 8) == nullptr);  // too big for a chunk
    pool.free(c);
    CHECK(pool.getUsed() == 0);
    TrackingAllocator tr;
    void* t = tr.allocate(24, 16);
    CHECK(reinterpret_cast<uintptr_t>(t) % 16 == 0);
    t = tr.resize(t, 24, 100, 16);
    tr.free(t);
    CHECK(tr.outstanding() == 0);
  }
}

// ---------------------------------------------------------------- containers
struct Counted {
  static inline int alive = 0;
  void* pad = nullptr;  // FreelistArray needs sizeof(T) >= sizeof(T*)
  int v;
  Counted(int x = 0) : v{x} { ++alive; }
  Counted(const Counted& o) : v{o.v} { ++alive; }
  Counted(Counted&& o) noexcept : v{o.v} { ++alive; }
  Counted& operator=(const Counted&) = default;
  Counted& operator=(Counted&&) = default;
  ~Counted() { --alive; }
  bool operator==(const Counted& o) const { return v == o.v; }
  bool operator<(const Counted& o) const { return v < o.v; }
};

static void testVector(MemoryAllocator& a, const char* name) {
  {
    Vector<String> v(size_t{2}, a);
    for (int i = 0; i < 300; ++i) {
      char b[32];
      std::snprintf(b, sizeof b, "item-%d", i);
      v.pushBack(String(b, a));
    }
    v.pushBack(v[0]);  // aliasing push during growth
    CHECK(v.len == 301 && v[300] == "item-0" && v[299] == "item-299");
    v.orderedRemove(0);
    CHECK(v[0] == "item-1");
    v.insert(String("front", a), 0);
    CHECK(v[0] == "front" && v[1] == "item-1");
    Vector<String> copy = v;
    CHECK(copy == v);
    copy.pop();
    CHECK(!(copy == v));  // operator== used to ignore length
    Vector<String> moved = std::move(copy);
    copy.pushBack(String("reuse after move", a));  // cap 0 used to loop forever
    CHECK(copy.len == 1);
    v.resize(10);
    CHECK(v.len == 10);
  }
  {
    Counted::alive = 0;
    {
      Vector<Counted> v(a);
      for (int i = 0; i < 100; ++i) v.emplaceBack(i);
      v.deleteVal(Counted(5));
      v.unorderedRemove(0);
      v.popBack();
      CHECK(Counted::alive == 97);
      auto idx = v.binarySearch(Counted(-1));
      CHECK(!idx);
    }
    CHECK(Counted::alive == 0);  // destructors actually run now
  }
  {
    Vector<int> v{{5, 1, 4, 2, 3}, a};
    v.sort();
    CHECK(v.binarySearch(4).value() == 3);
    CHECK(v.reduce<int>(2, 5, [](int& acc, int x) { acc += x; }).value() == 3 + 4 + 5);
  }
  std::printf("  Vector/String on %-12s ok\n", name);
}

static void testHash(MemoryAllocator& a, const char* name) {
  HashMap<int, String> m(a);
  for (int i = 0; i < 5000; ++i) m.insert(i, String("v", a));
  for (int i = 0; i < 5000; i += 2) m.erase(i);
  CHECK(m.size() == 2500 && m.contains(1) && !m.contains(2));
  HashMap<int, String> m2 = m;
  CHECK(m2 == m);
  HashMap<int, String> m3 = std::move(m2);
  m2.insert(7, String("x", a));  // moved-from must be reusable
  CHECK(m2.size() == 1 && *m2.find(7) == "x");
  m3.rehash(4096);
  CHECK(m3.size() == 2500 && m3.contains(4999));

  HashSet<int> s(a);
  for (int i = 0; i < 1000; ++i) s.insert(i % 300);
  CHECK(s.size() == 300);
  HashSet<int> t(a);
  for (int i = 150; i < 450; ++i) t.insert(i);
  CHECK((s & t).size() == 150 && (s | t).size() == 450);
  std::printf("  HashMap/HashSet on %-10s ok\n", name);
}

struct Ent {
  Handle16 handle;
  int v;
};

struct PNode : PriorityNode<PNode> {
  int key;
  explicit PNode(int k) : key{k} {}
  bool operator<(const PNode& o) const { return key < o.key; }
};

struct DNode : DequeNode<DNode> {
  int v;
  explicit DNode(int x) : v{x} {}
};

static void testMisc() {
  std::printf("misc:\n");
  // Xar::cap
  {
    Xar<int, 4> x;
    x.push_back(1);
    CHECK(x.cap() == 16);  // was 32
    for (int i = 0; i < 40; ++i) x.push_back(i);
    CHECK(x.cap() == 64);
  }
  // FreelistArray with non-trivial T: used to double-destroy in clear()
  {
    Counted::alive = 0;
    {
      FreelistArray<Counted> fa;
      size_t idx[50];
      for (int i = 0; i < 50; ++i) idx[i] = fa.emplace_with_index(i).y;
      for (int i = 0; i < 50; i += 3) fa.release(idx[i]);
      CHECK(fa.alive() == 50 - 17);
      size_t n = 0;
      for (auto [ref, i] : fa) {
        (void)ref;
        (void)i;
        ++n;
      }
      CHECK(n == fa.alive());
      (void)fa.push(Counted(99));
      CHECK(fa.alive() == 34);
    }
    CHECK(Counted::alive == 0);
  }
  // handle map overflow with an 8-bit index
  {
    DynamicHandleMap<Ent, Handle16> hm;
    Handle16 last{};
    int ok = 0;
    for (int i = 0; i < 300; ++i) {
      last = hm.add(Ent{{}, i});
      if (last) ++ok;
    }
    CHECK(ok == 255 && !last);  // used to wrap and alias earlier items
    StaticHandleMap<16, Ent, Handle16> sm;
    auto h = sm.add(Ent{{}, 1});
    CHECK(h && sm.get(*h)->v == 1);
    sm.remove(*h);
    CHECK(!sm.is_valid(*h));
  }
  // PriorityQueue
  {
    PriorityQueue<String, bool (*)(const String&, const String&)> pq(
        [](const String& a, const String& b) { return a.toStringView() < b.toStringView(); });
    pq.push(String("b"));
    pq.push(String("d"));
    pq.push(String("a"));
    pq.emplace("c");
    CHECK(pq.pop().value() == "d" && pq.pop().value() == "c" && pq.size() == 2);
    PriorityQueue<int> q;
    std::mt19937 r(9);
    for (int i = 0; i < 1000; ++i) q.push(int(r() % 10000));
    int prev = 1 << 30;
    while (!q.empty()) {
      int v = q.popUnsafe();
      CHECK(v <= prev);
      prev = v;
    }
  }
  // Intrusive pairing heap: deep heap destroy (was recursive)
  {
    TlsfAllocator t(16 * MB);
    {
      IntrusivePriorityQueue<PNode> h(t);
      for (int i = 0; i < 200000; ++i) h.emplace(i);
      for (int i = 0; i < 10; ++i) (void)h.pop();
      CHECK(h.peek()->key == 199989);
      PNode* n = h.emplace(-5);
      n->key = 1000000;
      h.updatePriority(n);
      CHECK(h.peek()->key == 1000000);
    }  // destructor walks ~200k nodes iteratively
    CHECK(t.stats().used_blocks == 0);
  }
  // Intrusive deque + iteration
  {
    BuddyAllocator b(64 * KB);
    {
      IntrusiveDeque<DNode> d(b);
      for (int i = 0; i < 10; ++i) d.emplaceBack(i);
      d.emplaceFront(-1);
      int sum = 0;
      for (DNode& n : d) sum += n.v;
      CHECK(sum == 44);
      auto f = d.popFront();
      CHECK(f->v == -1);
    }
    CHECK(b.getUsed() == 0);
  }
  // Tuple structured bindings
  {
    Tuple t(1, 2.5, String("x"));
    auto& [a, bb, c] = t;
    a = 7;
    CHECK(t.get<0>() == 7 && bb == 2.5 && c == "x");
  }
  // String
  {
    String s("hello");
    s += s;  // self-append across a reallocation
    CHECK(s == "hellohello");
    s.append(std::string_view("!!"));
    s.deleteVal('l');
    CHECK(s == "heoheo!!");
    CHECK(s.slice(0, 100) == "heoheo!!" && s.slice(50, 60).empty());
    auto f = s.findSubStr("oh");
    CHECK(f && f->x == 2 && f->y == 3);
    String m = std::move(s);
    s.pushBack('z');
    CHECK(s == "z" && m.len == 8);
  }
  // Smart pointers
  {
    auto a = makeShared<String>("shared");
    SharedPtr<String> b(a);  // non-const lvalue: used to call new String(a)
    CHECK(a.getStrongCount() == 2 && *b == "shared");
    WeakPtr<String> w = a;
    WeakPtr<String> w2;
    w2 = w;  // used to be defaulted -> double release
    CHECK(a.getWeakCount() == 2);
    a.reset();
    b.reset();
    CHECK(w.expired() && !w2.lock());
    UniquePtr<int> u;
    CHECK(!u);
    u = makeUnique<int>(3);
    CHECK(*u == 3);
  }
  std::printf("  Xar, FreelistArray, handle maps, queues, tuple, string, smart ptrs ok\n");
}

struct LN : DListNode { int v; explicit LN(int x) : v{x} {} };
struct CN : CListNode { int v; explicit CN(int x) : v{x} {} };
struct SN : SListNode { int v; explicit SN(int x) : v{x} {} };

static void testBatch2() {
  std::printf("batch 2:\n");
  // Deque / Queue with a non-trivial, non-default-constructible-friendly type
  {
    Counted::alive = 0;
    TlsfAllocator t(256 * KB);
    {
      Deque<String> d(t);
      for (int i = 0; i < 100; ++i) {
        char b[16];
        std::snprintf(b, sizeof b, "%d", i);
        if (i % 2) d.pushBack(String(b, t));
        else d.pushFront(String(b, t));
      }
      CHECK(d.size() == 100 && d.front() == "98" && d.back() == "99");
      d.pushBack(d.front());  // aliasing during growth
      CHECK(d.back() == "98");
      CHECK(d.popFront().value() == "98" && d.popBackUnsafe() == "98");
      Deque<String> c = d;
      CHECK(c == d);
      size_t n = 0;
      for (String& s : c) n += s.len;
      CHECK(n > 0);
      d.clear();  // must release the Strings now, not later
    }
    CHECK(t.stats().used_blocks == 0);
    {
      Deque<Counted> d;
      for (int i = 0; i < 37; ++i) d.emplaceBack(i);
      for (int i = 0; i < 10; ++i) d.dropFront();
      CHECK(Counted::alive == 27);  // old version kept popped/cleared objects alive
      d.clear();
      CHECK(Counted::alive == 0);
    }
    Queue<String> q;
    for (int i = 0; i < 50; ++i) q.emplaceBack("x");
    q.pop();
    CHECK(q.size() == 49 && q.peek() == "x");
    Queue<String> q2 = std::move(q);
    q.pushBack(String("reuse"));
    CHECK(q.size() == 1 && q2.size() == 49);
  }
  // FixedVector
  {
    FixedVector<int, 8> a{{1, 2, 3}};
    FixedVector<int, 8> b{{1, 2, 3}};
    b.pop();
    CHECK(!(a == b));
    a.arr[6] = -1;  // stale slot beyond len
    CHECK(a.binarySearch(3, [](int x, int y) { return x < y; }).value() == 2);
    FixedVector<int, 3> f{{1, 2, 3}};
    CHECK(!f.pushBack(4) && f.end() == f.begin() + 3);
    FixedVector<int, 8> r{{5, 1, 5, 2, 5}};
    r.deleteVal(5);
    CHECK(r.len == 2 && r[0] == 1 && r[1] == 2);
    CHECK(r.reduce<int>(1, 2, [](int& acc, int v) { acc += v; }).value() == 2);
  }
  // Fixed queues
  {
    FixedQueue<int, 4> q = {};
    for (int i = 0; i < 5; ++i) q.pushBack(int{i});
    CHECK(q.full() && q.popFront().value() == 0);
    FixedDeque<int, 4> d;
    d.pushFront(1);
    d.pushBack(2);
    CHECK(d.front() == 1 && d.back() == 2);
    FixedPriorityQueue<int, 16> pq;
    for (int v : {5, 9, 1, 7}) pq.push(int{v});
    CHECK(pq.pop().value() == 9 && pq.peek() == 7);
  }
  // Lists
  {
    BuddyAllocator b(64 * KB);
    {
      AllocatedDList<LN> l(b);
      for (int i = 0; i < 5; ++i) l.emplaceBack(i);
      auto it = l.end();
      --it;
      CHECK(it.curr && it->v == 4);  // --end() used to stay null
      l.list.reverse();
      CHECK(l.front()->v == 4 && l.back()->v == 0);
      AllocatedCList<CN> c(b);
      for (int i = 0; i < 5; ++i) c.emplaceBack(i);
      c.rotateForward();
      int sum = 0;
      for (CN& n : c) sum += n.v;
      CHECK(sum == 10 && c.front()->v == 1);
      AllocatedSList<SN> s(b);
      for (int i = 0; i < 5; ++i) s.emplaceBack(i);
      SN* mid = s.front()->next ? static_cast<SN*>(s.front()->next) : nullptr;
      auto removed = s.remove(mid);
      CHECK(removed && removed->v == 1 && s.size() == 4);
    }
    CHECK(b.getUsed() == 0);
  }
  // Str / Pair / Vec
  {
    Str s("hello");  // didn't compile before (no deduction guide)
    static_assert(sizeof(s.ptr) == 6);
    CHECK(s == "hello" && s == Str("hello") && !(s == Str("help")));
    CHECK(s.slice(1, 99) == "ello" && s.findSubStr("ll")->x == 2);
    constexpr Str c("abc");
    static_assert(c.containsSubStr("bc") && c.last() == 'c');
    Pair p{1, 2.5};
    auto [px, py] = p;
    CHECK(px == 1 && py == 2.5 && (p == Pair{1, 2.5}));
    constexpr Vec3<float> v = Vec3<float>{8, 8, 8} / Vec3<float>{2, 2, 2};
    static_assert(v.z == 4);  // was 16
    static_assert(Vec3<int>{1, 0, 0}.cross({0, 1, 0}) == Vec3<int>{0, 0, 1});
    static_assert((2 * Vec2<int>{1, 2}) == Vec2<int>{2, 4});
    static_assert(Concept::Numeric<int> && !Concept::Numeric<char32_t> && !Concept::Numeric<bool>);
  }
  std::printf("  Deque, Queue, Fixed*, lists, Str, Pair, Vec ok\n");
}

int main() {
  testAllocators();
  std::printf("containers:\n");
  {
    TlsfAllocator tlsf(512 * KB, 512 * KB);
    FreeListAllocator fl(8 * MB);
    BuddyAllocator bd(8 * MB);
    TrackingAllocator tr;
    testVector(heap_alloc, "Heap");
    testVector(tr, "Tracking");
    testVector(tlsf, "TLSF");
    testVector(fl, "FreeList");
    testVector(bd, "Buddy");
    testHash(tr, "Tracking");
    testHash(tlsf, "TLSF");
    testHash(fl, "FreeList");
    testHash(bd, "Buddy");
    CHECK(tr.outstanding() == 0);
    CHECK(tlsf.stats().used_blocks == 0 && tlsf.checkIntegrity());
    CHECK(fl.getUsed() == 0 && fl.checkIntegrity());
    CHECK(bd.getUsed() == 0 && bd.checkIntegrity());
  }
  testMisc();
  testBatch2();

  if (g_fail) {
    std::printf("\n%d FAILURES\n", g_fail);
    return 1;
  }
  std::printf("\nall tests passed\n");
  return 0;
}
