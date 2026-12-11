#pragma once

// Convenience header: every allocator in sl. Prefer including just the one you
// use (or allocator.hpp if you only need the MemoryAllocator interface).

#include "allocator.hpp"

#include "heap_allocator.hpp"
#include "tracking_allocator.hpp"

#include "arena_allocator.hpp"
#include "pool_allocator.hpp"
#include "stack_allocator.hpp"

#include "buddy_allocator.hpp"
#include "free_list_allocator.hpp"
#include "tlsf_allocator.hpp"
