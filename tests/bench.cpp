#include "stubs/optional_ref_shim.hpp"
#include "../memory/tlsf_allocator.hpp"
#include "../memory/free_list_allocator.hpp"
#include "../memory/buddy_allocator.hpp"
#include <chrono>
#include <random>
#include <vector>
HeapAllocator heap_alloc;
template <class A> double run(A& a) {
  std::mt19937 r(1); std::vector<void*> live; live.reserve(4096);
  auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < 2000000; ++i) {
    if (live.size() < 2000 && (r() & 1 || live.empty())) { void* p = a.allocate(16 + r() % 512, 16); if (p) live.push_back(p); }
    else { size_t k = r() % live.size(); a.free(live[k]); live[k] = live.back(); live.pop_back(); }
  }
  for (void* p : live) a.free(p);
  return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() / 2e6;
}
int main() {
  TlsfAllocator t(16 * MB); t.zero_memory = false;
  FreeListAllocator f(16 * MB); f.zero_memory = false;
  BuddyAllocator b(16 * MB); b.zero_memory = false;
  std::printf("malloc   %.1f ns/op\nTLSF     %.1f ns/op\nBuddy    %.1f ns/op\nFreeList %.1f ns/op\n", run(heap_alloc), run(t), run(b), run(f));
}
