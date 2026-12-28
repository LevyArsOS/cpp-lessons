# Intrusive Doubly Linked List & Embedded Free-List

## Table of Contents

1. [Overview](#overview)
2. [When Swap-and-Pop Is Not Enough](#when-swap-and-pop-is-not-enough)
3. [External Nodes (`std::list`) vs. Embedded Hooks](#external-nodes-stdlist-vs-embedded-hooks)
4. [Naive Approaches: `std::vector::erase` & `std::list`](#naive-approaches-stdvectorerase--stdlist)
5. [Optimized Design: `IntrusiveArenaList`](#optimized-design-intrusivearenalist)
6. [Benchmark Results](#benchmark-results)
7. [Common Pitfalls](#common-pitfalls)
8. [Diagnostics & Profiling](#diagnostics--profiling)
9. [Summary](#summary)

---

## Overview

In `VectorVsList`, swap-and-pop removes elements in $O(1)$ time by destroying element order. For ordered queues such as timers, active scheduler lists, or LRU caches, relative order must stay intact while supporting arbitrary $O(1)$ middle removals and `touch_front` moves.

This lesson compares three order-preserving designs across 50,000 elements and 50,000 erase + re-insert operations:

- `VectorOrderQueue`: `std::vector<uint32_t>` using `std::find` + `erase` ($O(n)$).
- `StdListQueue`: `std::list<uint32_t>` with iterator handles ($O(1)$ unlink, heap node per push/erase).
- `IntrusiveArenaList`: Pre-allocated contiguous `std::vector<Node>` arena with embedded `prev`/`next` 32-bit indices and an $O(1)$ free-list.

---

## When Swap-and-Pop Is Not Enough

Swap-and-pop moves the tail element into the removed slot, scrambling order. Whenever FIFO or LRU ordering matters, you need linked-list unlink semantics without paying `new`/`delete` per node.

---

## External Nodes (`std::list`) vs. Embedded Hooks

```mermaid
flowchart LR
    L1["std::list heap node (prev*, next*, value)"] --> L2["scattered heap node"]
    A["IntrusiveArenaList: contiguous std::vector<Node>"] --> N0["[0] value, prev, next, active"]
    N0 --> N1["[1] value, prev, next, active"]
    F["free_head_ (recycled slots, 0 heap allocs)"] --> N1
```

Embedding 32-bit `prev`/`next` indices directly inside each arena slot eliminates per-node `malloc`/`free` calls and shrinks link overhead from two 64-bit pointers (16 B) to two 32-bit indices (8 B).

---

## Naive Approaches: `std::vector::erase` & `std::list`

1. **`VectorOrderQueue`**: Linear search plus `memmove` shift costs `449.74 ms` (scaled from 5,000 ops).
2. **`StdListQueue`**: Keeps $O(1)$ erase/splice via an iterator array, but pays heap allocation and deallocation on every erase + push (`4.69 ms`).

---

## Optimized Design: `IntrusiveArenaList`

```cpp
bool erase(uint32_t idx) {
    if (idx >= nodes_.size() || !nodes_[idx].active) return false;
    unlink(idx);
    nodes_[idx].active = false;
    nodes_[idx].prev = kNullIndex;
    nodes_[idx].next = free_head_;
    free_head_ = idx;
    --size_;
    return true;
}

uint32_t push_back(uint32_t value) {
    if (free_head_ == kNullIndex) return kNullIndex;
    const uint32_t idx = free_head_;
    free_head_ = nodes_[idx].next;
    Node& n = nodes_[idx];
    n.value = value; n.active = true; n.prev = tail_; n.next = kNullIndex;
    if (tail_ != kNullIndex) nodes_[tail_].next = idx;
    else head_ = idx;
    tail_ = idx;
    ++size_;
    return idx;
}
```

Both `erase` and `push_back` run in strict $O(1)$ time with zero heap allocations after construction.

---

## Benchmark Results

Measured with `build/IntrusiveList_benchmark` (GCC 13.3 `-O2`, 50,000 elements, 50,000 erase + re-insert ops):

| Structure | Time (ms) | vs `std::list` | vs `std::vector::erase` |
|---|---:|---:|---:|
| `VectorOrderQueue` (scaled) | 449.74 | - | 1.00x |
| `StdListQueue` | 4.69 | 1.00x | 95.89x |
| `IntrusiveArenaList` | 0.52 | 9.07x | 869.25x |

---

## Common Pitfalls

1. **Double-erasing a handle**: Without the `nodes_[idx].active` check (or generational counters), erasing a recycled slot corrupts `free_head_`.
2. **Capacity exhaustion**: A fixed arena returns `kNullIndex` when full; size the arena for peak active count or handle full gracefully.
3. **Forgetting to update `head_` / `tail_`**: Removing the head or tail node must reassign `head_ = n.next` or `tail_ = n.prev`.

---

## Diagnostics & Profiling

- **ASan/UBSan (`./scripts/check`)**: Validates bounds and link consistency across 2,000 insertions, middle erases, `touch_front` moves, and free-list reuse.
- **Exact parity check**: Asserts `IntrusiveArenaList` produces the exact same sequence as `std::vector` and `std::list`.

---

## Summary

| Structure | Preserves Order? | Middle Erase | Per-Op Heap Alloc | Time (50k ops) |
|---|---|---|---|---:|
| `std::vector::erase` | Yes | $O(n)$ | 0 | 449.74 ms |
| `std::list` + handles | Yes | $O(1)$ | Yes (`malloc`/`free`) | 4.69 ms |
| `IntrusiveArenaList` | Yes | $O(1)$ | 0 | 0.52 ms (`9.07x` / `869.25x`) |
