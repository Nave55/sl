// sl usage examples. Each section is a function; main() runs them all.
// Build:  g++ -std=c++26 -I. examples.cpp      (or /std:c++latest on MSVC)

#include <cstdio>
#include "containers/array.hpp"
#include "containers/clist.hpp"
#include "containers/dequeue.hpp"
#include "containers/dlist.hpp"
#include "containers/fixed_queue.hpp"
#include "containers/fixed_vector.hpp"
#include "containers/free_list.hpp"
#include "containers/handle_map.hpp"
#include "containers/hash_map.hpp"
#include "containers/hash_set.hpp"
#include "containers/intrusive_queue.hpp"
#include "containers/pair.hpp"
#include "containers/priority_queue.hpp"
#include "containers/queue.hpp"
#include "containers/slist.hpp"
#include "containers/static_handle_map.hpp"
#include "containers/str.hpp"
#include "containers/string.hpp"
#include "containers/tuple.hpp"
#include "containers/vec.hpp"
#include "containers/vector.hpp"
#include "containers/xar.hpp"
#include "memory/arena_allocator.hpp"
#include "memory/buddy_allocator.hpp"
#include "memory/free_list_allocator.hpp"
#include "memory/memory_tracker.hpp"
#include "memory/pool_allocator.hpp"
#include "memory/smart_pointers.hpp"
#include "memory/stack_allocator.hpp"
#include "memory/tlsf_allocator.hpp"
#include "memory/tracking_allocator.hpp"
#include "tools/print.hpp"

HeapAllocator heap_alloc;  // the one definition of the global default allocator
TrackingAllocator tracking_alloc;
ArenaAllocator arena_alloc(1 * MB);
PoolAllocator pool_alloc(1 * MB, 64);
StackAllocator stack_alloc(1 * MB);
MemoryTracker tracker;

// ============================================================================
// 1.                       Vector & FixedVector
// ============================================================================

void vectorExamples() {
  FixedVector<int, 10> fvec({1, 2, 3, 4, 5});
  fvec.print(printDigit);  // [1, 2, 3, 4, 5]

  // pushBack/insert report failure instead of silently dropping
  FixedVector<int, 2> tiny({1, 2});
  if (!tiny.pushBack(3)) std::printf("tiny is full\n");

  {
    TempArena tmp(arena_alloc);  // everything below is released at scope end
    Vector<int> vec({1, 2, 3, 4, 5}, 10, arena_alloc);
    vec.mapIter([](auto& x) { x *= x; });
    vec.print(printDigit);  // [1, 4, 9, 16, 25]
    auto prod = [](auto& init, auto i) { init *= i; };
    std::printf("%d\n", vec.sum<int>().value());         // 55
    std::printf("%d\n", vec.reduce<int>(prod).value());  // 14400
  }

  // Vector now handles non-trivial element types correctly
  Vector<String> names(tracking_alloc);
  names.pushBack(String("ada", tracking_alloc));
  names.emplaceBack("grace", tracking_alloc);                  // constructs in place, returns T&
  std::printf("%s %s\n", names[0].c_str(), names[1].c_str());  // ada grace
}

// ============================================================================
// 2.                               Array
// ============================================================================

void arrayExamples() {
  constexpr Array<int, 5> array({11, 22, 33, 44, 55});
  array.print(printDigit);
}

// ============================================================================
// 3.                            String & Str
// ============================================================================

void stringExamples() {
  String str("Hello World!", tracking_alloc);
  auto [l, r] = str.findSubStr("World").value();
  std::printf("start: %zu end: %zu\n", l, r);  // start: 6 end: 10

  str += " Again";
  std::printf("%s\n", str.c_str());  // Hello World! Again

  constexpr Str cstr("Hello");  // N is deduced: Str<5>
  static_assert(cstr.containsSubStr("ell"));
  cstr.println();  // Hello
}

// ============================================================================
// 4.                           HashSet & HashMap
// ============================================================================

// HashMap/HashSet parameters: slab_size, slabs, bucket_amt, alloc.
// Pre-allocates `slabs` slabs of `slab_size` nodes each up front, setting initial
// capacity (cap = slab_size * slabs) so pool allocators get predictable block sizes.
// When `len` exceeds `cap`, additional slabs are allocated automatically.

void hashExamples() {
  const HashSet<int> set1({10, 30, 40}, 32, tracking_alloc);
  const HashSet<int> set2({15, 35, 40}, 32, tracking_alloc);
  auto const set3 = set1 & set2;
  set3.print(printDigit);  // HashSet { 40 }

  HashMap<int, int> mp(32, 4, 64, tracking_alloc);
  mp.insert(1, 20);
  mp.insert(3, 29);
  mp.insert(4, 23);
  mp.print(printDigit, printDigit);
  std::printf("%d\n", mp.at(1).value());  // 20
}

// ============================================================================
// 5.                                 Tuple & Pair
// ============================================================================

void tupleExamples() {
  constexpr Tuple<int, float> tup(211, 20.3f);
  std::printf("%d\n", tup.get<0>());  // 211

  auto [id, weight] = Tuple(7, 1.5f);    // deduction guide + structured bindings
  std::printf("%d %.1f\n", id, weight);  // 7 1.5

  Pair p{3, 4.0};                      // Pair<int, double>
  std::printf("%d %.1f\n", p.x, p.y);  // 3 4.0
}

// ============================================================================
// 6.                    Smart Pointers & Intrusive Pointer
// ============================================================================

struct Foo : public RefCounted {
  int* ptr;

  explicit Foo(int val)
      : ptr{tracking_alloc.alloc(val)} {}

  ~Foo() override {
    tracking_alloc.free(ptr);
  }

  void print() {
    std::printf("Foo val = %d\n", *ptr);
  }
};

void smartPointerExamples() {
  IntrusivePtr<Foo> a(new Foo(42));
  IntrusivePtr<Foo> b = a;                    // refcount 2
  b->print();                                 // Foo val = 42
  std::printf("refs: %u\n", a->ref_count());  // refs: 2
  // Foo is deleted when the last IntrusivePtr goes away

  auto shared = makeShared<String>("shared");  // use makeShared, not SharedPtr(args...)
  WeakPtr<String> weak = shared;
  if (auto locked = weak.lock()) std::printf("%s\n", locked->c_str());  // shared
  shared.reset();
  std::printf("expired: %d\n", weak.expired());  // expired: 1

  auto unique = makeUnique<int>(5);  // UniquePtr<int>() is now null, not new int()
  std::printf("%d\n", *unique);      // 5
}

// ============================================================================
// 7.                             MemoryTracker
// ============================================================================

void trackerExamples() {
  int* ptr = tracker.alloc(20);
  *ptr = 20;
  std::printf("%d\n", *ptr);
  tracker.dealloc(ptr);

  tracker.memReport();
  /*
  20
  Memory Usage:
    Allocated: 4 bytes
    Freed:     4 bytes
  */
}

// ============================================================================
// 8.               TLSF, Free-List & Buddy allocators
// ============================================================================

void generalAllocatorExamples() {
  // TLSF: O(1) alloc/free/resize. Second argument = grow by >= this much when full.
  TlsfAllocator tlsf(256 * KB, 256 * KB);
  {
    Vector<int> v(tlsf);
    for (int i = 0; i < 1000; ++i) v.pushBack(int{i});
    HashMap<int, String> m(tlsf);
    m.insert(1, String("one", tlsf));
    auto s = tlsf.stats();
    std::printf("TLSF: %zu used blocks in %zu pool(s)\n", s.used_blocks, s.pools);
  }  // containers free into TLSF; everything coalesces back into one block

  // Free-list: address-ordered with coalescing; pick first-fit or best-fit.
  FreeListAllocator fl(64 * KB, FreeListAllocator::Policy::BestFit);
  void* a = fl.allocate(100, 16);
  void* b = fl.allocate(200, 64);
  fl.free(a);
  fl.free(b);
  std::printf("FreeList used after frees: %zu\n", fl.getUsed());  // 0

  // Buddy: power-of-two blocks, O(log n), cheap coalescing.
  BuddyAllocator buddy(64 * KB);
  auto* ent = buddy.create<Vec3<float>>(1.0f, 2.0f, 3.0f);
  std::printf("Buddy used: %zu\n", buddy.getUsed());  // one 32-byte block
  buddy.destroy(ent);

  // Any of them can back a fixed buffer you own (no heap at all):
  alignas(16) static unsigned char scratch[32 * KB];
  TlsfAllocator scratch_tlsf(scratch, sizeof(scratch));
  Deque<int> d(scratch_tlsf);
  d.pushBack(1);
  d.pushFront(0);
  std::printf("deque: %d %d\n", d[0], d[1]);  // deque: 0 1
}

// ============================================================================
// 9. Singly-Linked List (SList & AllocatedSList)
// ============================================================================

struct Task : SListNode {
  int id;
  explicit Task(int id)
      : id{id} {}
};

void slistExamples(MemoryAllocator& pool_alloc) {
  // --- A. Stack / Non-Owning SList ---
  Task t1{1}, t2{2}, t3{3};
  SList<Task> stack_list;
  stack_list.pushBack(&t1);
  stack_list.pushBack(&t3);
  stack_list.insertAfter(&t1, &t2);  // [1, 2, 3]

  stack_list.reverse();  // [3, 2, 1]
  for (const Task& t : stack_list) {
    std::printf("%d ", t.id);
  }
  std::printf("\n");

  // Unlink before stack nodes go out of scope
  while (!stack_list.empty()) {
    stack_list.popFront();
  }

  // --- B. Allocator-Owned SList ---
  AllocatedSList<Task> alloc_list{pool_alloc};
  Task* n1 = alloc_list.emplaceBack(10);
  alloc_list.emplaceFront(5);
  alloc_list.emplaceAfter(n1, 20);  // [5, 10, 20]

  // Pop returns UniqueNodePtr<Task>, freeing automatically when `popped` leaves scope
  if (auto popped = alloc_list.popFront()) {
    std::printf("Popped: %d\n", popped->id);  // 5
  }
  // Remaining nodes (10, 20) are automatically destroyed and freed when `alloc_list` destructs
}

// ============================================================================
// 10. Doubly-Linked List (DList & AllocatedDList)
// ============================================================================

struct Entity : DListNode {
  int id;
  explicit Entity(int id)
      : id{id} {}
};

void dlistExamples(MemoryAllocator& pool_alloc) {
  // --- A. Stack / Non-Owning DList ---
  Entity e1{1}, e2{2}, e3{3};
  DList<Entity> stack_dlist;
  stack_dlist.pushBack(&e2);
  stack_dlist.insertBefore(&e2, &e1);
  stack_dlist.insertAfter(&e2, &e3);  // [1, 2, 3]

  // Walk backward using reverse iterators
  for (auto it = stack_dlist.rbegin(); it != stack_dlist.rend(); ++it) {
    std::printf("%d ", it->id);  // 3 2 1
  }
  std::printf("\n");

  // --end() now steps back to the tail
  auto last = stack_dlist.end();
  --last;
  std::printf("Last: %d\n", last->id);  // 3

  // O(1) arbitrary unlink without searching
  stack_dlist.remove(&e2);  // [1, 3]

  while (!stack_dlist.empty()) {
    stack_dlist.popFront();
  }

  // --- B. Allocator-Owned DList ---
  AllocatedDList<Entity> alloc_dlist{pool_alloc};
  Entity* a = alloc_dlist.emplaceBack(100);
  Entity* b = alloc_dlist.emplaceBack(200);
  alloc_dlist.emplaceBefore(b, 150);  // [100, 150, 200]

  // O(1) arbitrary removal returning RAII UniqueNodePtr<Entity>
  if (auto removed = alloc_dlist.remove(a)) {
    std::printf("Removed: %d\n", removed->id);  // 100
  }

  // Pop from back
  if (auto tail = alloc_dlist.popBack()) {
    std::printf("Popped back: %d\n", tail->id);  // 200
  }
}

// ============================================================================
// 11. Circular Doubly-Linked List (CList & AllocatedCList)
// ============================================================================

struct Player : CListNode {
  int id;
  explicit Player(int id)
      : id{id} {}
};

void clistExamples(MemoryAllocator& pool_alloc) {
  // --- A. Stack / Non-Owning CList ---
  Player p1{1}, p2{2}, p3{3};
  CList<Player> stack_clist;
  stack_clist.pushBack(&p1);
  stack_clist.pushBack(&p2);
  stack_clist.pushBack(&p3);  // [1, 2, 3] (circular)

  // O(1) round-robin cursor rotation
  std::printf("Turn: %d\n", stack_clist.front()->id);  // 1
  stack_clist.rotateForward();
  std::printf("Turn: %d\n", stack_clist.front()->id);  // 2
  stack_clist.rotateBackward();
  std::printf("Turn: %d\n", stack_clist.front()->id);  // 1

  // Range-based for loop visits each element once and terminates cleanly
  for (const Player& p : stack_clist) {
    std::printf("%d ", p.id);
  }
  std::printf("\n");

  while (!stack_clist.empty()) {
    stack_clist.popFront();
  }

  // --- B. Allocator-Owned CList ---
  AllocatedCList<Player> alloc_clist{pool_alloc};
  Player* x = alloc_clist.emplaceBack(10);
  alloc_clist.emplaceBack(20);
  alloc_clist.emplaceAfter(x, 15);  // [10, 15, 20]

  alloc_clist.rotateForward();  // Head is now 15
  if (auto active = alloc_clist.popFront()) {
    std::printf("Eliminated: %d\n", active->id);  // 15; head advances to 20
  }
}

// ============================================================================
// 12. Ring-Buffer Queue, Deque, PriorityQueue & Intrusive Queue
// ============================================================================

struct Job : IntrusiveQueueNode {
  int id;
  explicit Job(int id)
      : id{id} {}
};

void queueExamples(MemoryAllocator& tracking_alloc, MemoryAllocator& pool_alloc) {
  // --- A. Ring-Buffer Queue ---
  Queue<int> q(2, tracking_alloc);
  q.pushBack(20);
  q.pushBack(30);
  q.pushBack(40);  // grows automatically
  q.pop();
  std::printf("%d\n", q.peek());  // 30
  std::printf("%d\n", q.back());  // 40

  FixedQueue<int, 20> fq;
  fq.pushBack(20);
  fq.pushBack(30);
  fq.pushBack(40);
  fq.pop();
  printValN("fq peek: ", fq.peek());

  // --- B. Deque (push/pop at both ends, range-for) ---
  Deque<String> dq(tracking_alloc);
  dq.emplaceBack("middle", tracking_alloc);
  dq.emplaceFront("front", tracking_alloc);
  dq.emplaceBack("back", tracking_alloc);
  for (const String& s : dq) std::printf("%s ", s.c_str());  // front middle back
  std::printf("\n");
  dq.clear();  // destroys the Strings right away

  // --- C. PriorityQueue (max-heap by default) ---
  PriorityQueue<int> pq(tracking_alloc);
  for (int v : {5, 1, 9, 3}) pq.push(int{v});
  while (auto top = pq.pop()) std::printf("%d ", *top);  // 9 5 3 1
  std::printf("\n");

  // --- D. Allocator-Owned Intrusive Queue ---
  AllocatedIntrusiveQueue<Job> jobs{pool_alloc};
  jobs.emplaceBack(101);
  jobs.emplaceBack(102);

  if (auto current = jobs.popFront()) {
    std::printf("%d\n", current->id);  // 101
  }
}

// ============================================================================
// 13. Exponential Array (Xar & FreelistArray)
// ============================================================================

struct Bullet {
  float x = 0.0f;
  float y = 0.0f;
  float speed = 10.0f;
};

void xarExamples(MemoryAllocator& heap_alloc) {
  // --- A. Pointer-Stable Xar ---
  Xar<int, 4> numbers(heap_alloc);
  int* first_ptr = numbers.push_back_and_get_ptr(42);

  // Growing across new chunks never relocates existing chunks
  for (int i = 0; i < 100; ++i) {
    numbers.push_back(i);
  }

  std::printf("First: %d, Len: %zu, Cap: %zu\n", *first_ptr, numbers.len(), numbers.cap());
  // First: 42, Len: 101, Cap: 128

  for (auto [val, idx] : numbers) {
    if (idx < 3) {
      std::printf("[%zu] = %d\n", idx, val);
    }
  }

  numbers.unordered_remove(0);
  if (auto popped = numbers.pop_safe()) {
    std::printf("Popped: %d\n", *popped);
  }

  // --- B. Intrusive FreelistArray ---
  FreelistArray<Bullet, 4> bullets(heap_alloc);
  [[maybe_unused]] auto [b0, idx0] = bullets.push_with_index({.x = 0.0f, .y = 0.0f});
  [[maybe_unused]] auto [b1, idx1] = bullets.push_with_index({.x = 5.0f, .y = 1.0f});

  // Release slot 0 back to the intrusive freelist and reuse it
  bullets.release(idx0);
  [[maybe_unused]] auto [b2, reused_idx] = bullets.push_with_index({.x = 9.0f, .y = 9.0f});
  std::printf("Reused slot: %zu\n", reused_idx);  // 0

  // Iterates only active elements, skipping freed slots
  for (auto [bullet, idx] : bullets) {
    bullet.x += bullet.speed;
    std::printf("Bullet [%zu] x=%.1f\n", idx, bullet.x);
  }

  Bullet removed = bullets.pop(idx1);
  std::printf("Popped bullet speed: %.1f\n", removed.speed);
  std::printf("Alive bullets: %zu\n", bullets.alive());  // 1
}

// ============================================================================
// 14. Generational Handle Maps (DynamicHandleMap & StaticHandleMap)
// ============================================================================

struct Enemy {
  int hp = 100;
  float x = 0.0f;
  Handle32 handle{};
};

struct Particle {
  float x = 0.0f;
  float y = 0.0f;
  Handle16 handle{};
};

void handleMapExamples(MemoryAllocator& heap_alloc) {
  // --- A. Allocator-Backed DynamicHandleMap ---
  DynamicHandleMap<Enemy, Handle32> enemies{heap_alloc};

  Handle32 goblin = enemies.add({.hp = 50, .x = 12.0f});
  [[maybe_unused]] Handle32 dragon = enemies.emplace(500, 90.0f);

  if (Enemy* e = enemies.get(goblin)) {
    e->hp -= 20;
  }

  // Removing recycles the slot and increments generation; old handles stay invalid
  enemies.remove(goblin);
  Handle32 skeleton = enemies.add({.hp = 30, .x = 4.0f});
  std::printf("Goblin valid: %d | Skeleton valid: %d\n", enemies.is_valid(goblin),
              enemies.is_valid(skeleton));  // Goblin valid: 0 | Skeleton valid: 1

  for (auto [enemy, handle] : enemies) {
    std::printf("Enemy [%u:%u] hp=%d\n", unsigned{handle.idx}, unsigned{handle.gen}, enemy.hp);
  }

  // add() returns an invalid handle (idx == 0) once the index type is exhausted
  // (e.g. 255 items for Handle16) instead of silently wrapping around:
  //   if (!enemies.add({...})) { /* full */ }

  // --- B. Stack-Allocated StaticHandleMap ---
  // Holds up to 31 active items (N - 1 due to index 0 sentinel)
  StaticHandleMap<32, Particle, Handle16> particles;

  auto p1 = particles.add({.x = 1.0f, .y = 2.0f});
  [[maybe_unused]] auto p2 = particles.add({.x = 3.0f, .y = 4.0f});

  if (p1) {
    if (Particle* ptr = get(particles, *p1)) {
      ptr->y += 5.0f;
    }
    remove(particles, *p1);
  }

  std::printf("Active particles: %zu / %zu\n", len(particles), cap(particles));  // 1 / 31

  for (auto [particle, handle] : particles) {
    particle.y -= 9.8f;
    std::printf("Particle [%u:%u] y=%.1f\n", unsigned{handle.idx}, unsigned{handle.gen},
                particle.y);
  }

  clear(particles);
}

int main() {
  vectorExamples();
  arrayExamples();
  stringExamples();
  hashExamples();
  tupleExamples();
  smartPointerExamples();
  trackerExamples();
  generalAllocatorExamples();
  slistExamples(pool_alloc);
  dlistExamples(pool_alloc);
  clistExamples(pool_alloc);
  queueExamples(tracking_alloc, pool_alloc);
  xarExamples(heap_alloc);
  handleMapExamples(heap_alloc);

  tracking_alloc.memReport();  // user bytes allocated == freed
}
