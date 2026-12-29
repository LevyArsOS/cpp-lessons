# Glossary

Shared vocabulary of this project. Lessons, code names, commits and discussions use these terms
exactly; a concept that needs a sentence to explain gets an entry here instead.

| Term | Meaning | Not to be confused with |
|---|---|---|
| Lesson | One topic folder under `lessons/` with examples, a benchmark and a tutorial in English and Brazilian Portuguese | A single tutorial file |
| Tutorial | The explanatory text of a lesson (`Tutorial/en.md`, `Tutorial/pt-br.md`) | The benchmark report (`Benchmark.md`) |
| Benchmark | A benchmark executable measuring the lesson's scenarios; run on demand, never in `scripts/check` | A unit test |
| Hot path | Per-frame or per-tick simulation code executed thousands of times per frame | One-time initialization or loading code |
| Arena allocator | Contiguous buffer allocator that advances a pointer per allocation and resets in bulk | General-purpose heap (`new`/`delete`) |
| Free-list pool | A fixed-capacity object allocator maintaining an intrusive singly linked list of recycled slots | Linear arena allocator |
| Slab allocator | An allocator carving memory into fixed-size chunks for same-sized object types | General-purpose variable allocator |
| Swap-and-pop | $O(1)$ removal from a contiguous array by overwriting the target slot with the back element and popping | Order-preserving `std::vector::erase` ($O(n)$) |
| Pointer chasing | Following scattered heap pointers during iteration, defeating CPU hardware prefetching | Linear contiguous traversal |
| SoA (Structure of Arrays) | Storing each field of an entity collection in its own contiguous array (`x[]`, `y[]`, `z[]`) for maximum cache-line density | AoS (`std::vector<Entity>`) |
| Static dispatch (CRTP) | Compile-time polymorphism via Curiously Recurring Template Pattern enabling full inlining without vtable indirection | Dynamic `virtual` dispatch |
| Heterogeneous lookup | Querying an associative container (`std::unordered_map`) via `std::string_view` (`is_transparent`) without constructing a temporary `std::string` key | Allocating a `std::string` key per lookup |
| Hardware prefetcher | CPU unit that detects sequential or strided memory access patterns and loads upcoming 64-byte cache lines into L1/L2 before instructions request them | Software `__builtin_prefetch` hints |
| Translation Lookaside Buffer (TLB) | Small hardware cache translating virtual memory addresses to physical page addresses; scattered heap allocations increase TLB misses | CPU L1/L2/L3 data cache |
| Branch Target Buffer (BTB) | CPU predictor caching the target address of indirect jumps and `virtual` calls; shuffled polymorphic types trigger frequent BTB mispredictions | Conditional branch direction predictor |
| Inlining | Compiler optimization replacing a function call with the callee body directly at the call site, unlocking constant propagation and SIMD vectorization | Indirect `virtual` call (`call *(%rax)`) |
| Sparse set | Dual-array ECS container pairing an `EntityId`-indexed `sparse` array with packed `dense_entities` and `dense_data` arrays for $O(1)$ lookup, $O(1)$ swap-and-pop removal, and contiguous iteration | Hash-bucketed `std::unordered_map` |
| Polymorphic memory resource (`std::pmr`) | C++17 `<memory_resource>` abstraction decoupling container types (`std::pmr::vector`) from their backing `memory_resource*` allocation strategy | Compile-time template allocator (`std::allocator<T>`) |
| Trivially copyable type | A C++ type (`std::is_trivially_copyable_v<T>`) whose bytes can be safely copied via `std::memcpy` into a `std::span<std::byte>` without invoking constructors or virtual tables | Types owning heap pointers (`std::string`, `std::vector`) |
| Move semantics (`noexcept`) | Transferring ownership of a heap resource (`std::exchange` on raw pointers) in $O(1)$ time with `noexcept` so `std::vector` growth uses `std::move_if_noexcept` | Deep copy constructor allocating and copying the entire buffer |
| Structure padding | Invisible alignment bytes inserted by the compiler between struct members or at the tail so every field satisfies `alignof(T)` | Explicit user-reserved byte arrays or `#pragma pack(1)` |
| False sharing | Cache-coherency ping-pong caused when multiple CPU threads write to distinct structs that share the same 64-byte cache line | A logical data race on the same variable |
| Chunked job system | A persistent worker thread pool where workers atomically claim contiguous index ranges (`chunk_size`) so each core owns private cache lines | Per-element `std::mutex` locking or interleaved striding |
| Flat spatial grid | Pre-allocated uniform 2D grid using counting-sort `cell_counts_`, prefix-sum `cell_offsets_`, and a single contiguous `sorted_entities_` buffer with zero per-frame heap allocations | `std::vector<std::vector<uint32_t>>` per-cell heap allocations |
| Intrusive arena list | Doubly linked list embedding 32-bit `prev`/`next` indices inside a pre-allocated contiguous `std::vector<Node>` arena with an $O(1)$ recycled free-list | `std::list<T>` external heap nodes or $O(n)$ `std::vector::erase` shifts |
| SIMD broadcast (splat) | Replicating a scalar matrix coefficient into every lane of a vector register (`_mm_set1_ps` / `_mm256_set1_ps`) before entering a vertical SoA batch loop | Horizontal AoS dot products requiring cross-lane shuffles |
| Cache-line padding (`alignas(64)`) | Aligning and sizing per-thread mutable structs to a full 64-byte cache line so distinct cores never invalidate each other's L1 lines | Logical mutex synchronization |

