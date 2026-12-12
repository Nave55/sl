# sl (custom std library for c++)

## Uses C++ 26

#### Aim is to provide a std library which improves compile times and allows for use of custom allocators on anything that allocates
#### The following libraries were translated from Odin's std library - Xar, free list, static handle map, dynamic handle map, tlsf
#### The inspiration for the custom aallocators also comes form the series by GingerBill - https://www.gingerbill.org/series/memory-allocation-strategies/


**Currently Contains:**

- **Custom Allocators** - Arena, Pool, Stack, Heap, Tracking
- **Custom Pmr Allocator** - Arena
- **Array** - Array<T, N>
- **Fixed Dynamic Array** - Fixed_Vector\<T, N>
- **Dynamic Array** - Vector\<T>
- **Exponential Array** - Xar\<T, Shift>, FreelistArray\<T, Shift>
- **FixedQueue** - FixedQueue\<T, N>
- **Queue** - Queue\<T>
- **Intrusive Queue** - IntrusiveQueue\<T>, AllocatedIntrusiveQueue\<T>
- **FixedDeque** - FixedDeque\<T, N>
- **Deque** - Deque\<T>
- **Intrusive Deque** - IntrusiveDeque\<T>, AllocatedIntrusiveDeque\<T>
- **FixedPriorityQueue** - FixedPriorityQueue\<T, N, Compare>
- **Priority Queue** - PriorityQueue\<T, Compare>
- **Intrusive Priority Queue** - IntrusivePriorityQueue\<T, Compare>, AllocatedIntrusivePriorityQueue\<T, Compare>
- **Singly-Linked List** - SList\<T>, AllocatedSList\<T>
- **Doubly-Linked List** - DList\<T>, ALlocatedDList\<T>
- **Circular List** - CList\<T>, AllocatedCList\<T>
- **Hash Table** - Hash_Map\<K, V>
- **Hash Set** - Hash_Set\<V> 
- **Handle Maps** - Handle16, Handle32, Handle64, DynamicHandleMap\<T, Handle>, StaticHandleMap\<N, T, Handle>
- **Dynamic String** - String
- **Fixed Size String** - Str\<N>
- **Pair** - Pair<T1, T2>
- **Vec** - Vec2<T>, Vec3<T> 
- **Tuple** - Tuple<T..>
- **Smart Pointers** - Unique, Shared, Weak, Intrusive, UniqueNodePtr
- **Memory Tracking**
- **Extra Tools**
