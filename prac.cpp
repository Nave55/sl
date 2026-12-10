#include "containers/array.hpp"
#include "containers/fixed_queue.hpp"
#include "containers/fixed_vector.hpp"
#include "containers/intrusive_queue.hpp"
// #include "containers/hash_map.hpp"
#include "containers/hash_set.hpp"
#include "containers/queue.hpp"
// #include "containers/pair.hpp"
#include "containers/str.hpp"
#include "containers/string.hpp"
#include "containers/tuple.hpp"
#include "containers/vector.hpp"
#include "memory/allocators.hpp"
#include "memory/memory_tracker.hpp"
#include "memory/smart_pointers.hpp"
// #include tools/cstring_tools.hpp"
// #include tools/input.hpp"
#include "tools/print.hpp"

#define printf std::printf

HeapAllocator heap_alloc;
TrackingAllocator tracking_alloc;
ArenaAllocator arena_alloc(1 * MB);
PoolAllocator pool_alloc(1 * MB, 64);
StackAllocator stack_alloc(1 * MB);
MemoryTracker tracker;

struct Foo : public RefCounted {
  int* ptr;

  Foo(int val)
      : ptr{tracking_alloc.alloc(val)} {}

  ~Foo() {
    tracking_alloc.free(ptr);
  }

  void print() {
    printf("Foo val = %d\n", *ptr);
  }
};

int main() {
  {
    const HashSet<int> set1({10, 30, 40}, 32, tracking_alloc);
    const HashSet<int> set2({15, 35, 40}, 32, tracking_alloc);
    auto const set3 = set1 & set2;
    set3.print(printDigit);
  }

  {
    TempArena tmp(arena_alloc);
    Vector<int> vec({1, 2, 3, 4, 5}, 10, arena_alloc);
    vec.mapIter([](auto& x) { x *= x; });
    vec.print(printDigit);
    auto prod = [](auto& init, auto i) { init *= i; };
    auto val = vec.sum<int>().value();
    auto p_val = vec.reduce<int>(prod).value();
    printf("%d\n", val);
    printf("%d\n", p_val);
  }

  {
    String str("Hello World!", tracking_alloc);
    auto [l, r] = str.findSubStr("World").value();
    printf("start: %zu end: %zu\n", l, r);
  }

  constexpr Str<5> cstr("Hello");
  cstr.println();

  FixedVector<int, 10> fvec({1, 2, 3, 4, 5});
  fvec.print(printDigit);

  constexpr Array<int, 5> array({11, 22, 33, 44, 55});
  array.print(printDigit);

  constexpr Tuple<int, float> tup(211, 20.3f);
  printf("%d\n", tup.get<0>());

  {
    Foo foo(20);
    foo.print();
  }

  FixedQueue<int, 100> fq;
  fq.pushBack(20);
  fq.pushBack(30);
  fq.pushBack(40);
  fq.pop();
  printf("%d\n", fq.peek());
  printf("%d\n", fq.back());

  {
    Queue<int> q(2, tracking_alloc);
    q.pushBack(20);
    q.pushBack(30);
    q.pushBack(40);
    q.pop();
    printf("%d\n", q.peek());
    printf("%d\n", q.back());
  }

  // Using an arena or pool allocator:
  struct Job : IntrusiveQueueNode {
    int id;
    Job(int id)
        : id{id} {}
  };

  AllocatedIntrusiveQueue<Job> jobs{pool_alloc};
  jobs.emplaceBack(101);
  jobs.emplaceBack(102);

  if (auto current = jobs.popFront()) {
    printf("%d\n", current->id);
  }

  int* i = tracking_alloc.alloc(int(20));
  tracking_alloc.free(i);
  tracking_alloc.memReport();
}
