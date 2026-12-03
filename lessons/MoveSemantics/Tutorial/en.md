# Move Semantics, `noexcept`, & NRVO in C++20

## Table of Contents

- [Introduction](#introduction)
- [What Actually Happens Under the Hood?](#what-actually-happens-under-the-hood)
- [Step-by-Step Code Walkthrough](#step-by-step-code-walkthrough)
  - [1. `CopyOnlyChunk` (Rule-of-3 Baseline)](#1-copyonlychunk-rule-of-3-baseline)
  - [2. `MovableChunk` (`noexcept` Rule of 5)](#2-movablechunk-noexcept-rule-of-5)
  - [3. NRVO in Factory Functions](#3-nrvo-in-factory-functions)
- [Benchmark Results](#benchmark-results)
- [Common Pitfalls & When NOT to Use This](#common-pitfalls--when-not-to-use-this)
- [How to Diagnose Hidden Copies](#how-to-diagnose-hidden-copies)
- [Summary Comparison](#summary-comparison)

---

## Introduction

Resource-owning types—such as navigation mesh chunks, pathfinding waypoint arrays, or decoded audio frames—often manage a heap buffer (`Waypoint* data_`). Without move semantics, passing or growing a `std::vector` of chunks allocates a brand-new 16 KB buffer and copies every element on every transfer and reallocation.

Implementing `noexcept` move constructors and move assignment operators turns a 16 KB `std::copy_n` into an $O(1)$ pointer swap (`std::exchange`), running **676.00x faster** in our benchmark.

---

## What Actually Happens Under the Hood?

When `MovableChunk(MovableChunk&& other) noexcept` runs:
1. It steals `other.data_` and `other.size_` using `std::exchange(other.data_, nullptr)` and `std::exchange(other.size_, 0)`.
2. Zero heap allocations occur; the moved-from object remains valid and safe to destroy (`delete[] nullptr` is a no-op).
3. Marking the move constructor **`noexcept`** tells `std::vector`'s `std::move_if_noexcept` that moving during capacity growth cannot throw, avoiding fallback to deep copies!

```mermaid
flowchart LR
    subgraph Copy["CopyOnlyChunk (24.130 ms)"]
        C1["source[i] (16 KB heap)"] --> C2["new Waypoint[1024]"]
        C2 --> C3["std::copy_n (3,023 deep copies)"]
    end

    subgraph Move["MovableChunk noexcept (0.036 ms)"]
        M1["source[i] (data_ = 0x1000)"] --> M2["std::exchange(data_, nullptr)"]
        M2 --> M3["dst.data_ = 0x1000 (0 copies, O(1))"]
    end
```

---

## Step-by-Step Code Walkthrough

### 1. `CopyOnlyChunk` (Rule-of-3 Baseline)

In [move_semantics.hpp](../include/move_semantics.hpp), `CopyOnlyChunk` defines only copy constructor, copy assignment, and destructor. Pushing 1,000 chunks into a growing `std::vector` triggers **3,023 deep copies** (`24.130 ms`).

### 2. `MovableChunk` (`noexcept` Rule of 5)

`MovableChunk` adds `noexcept` move operations:

```cpp
MovableChunk(MovableChunk&& other) noexcept
    : size_(std::exchange(other.size_, 0)),
      data_(std::exchange(other.data_, nullptr)) {
    ++move_count_;
}
```

### 3. NRVO in Factory Functions

`make_chunk` returns `return chunk;` directly (never `return std::move(chunk);`), allowing Named Return Value Optimization (NRVO) to construct the chunk directly in the caller's slot.

---

## Benchmark Results

Measured with `./build/MoveSemantics_benchmark` (`g++ 13.3.0 -std=c++20 -O2`) over 1,000 chunks x 1,024 waypoints with `std::vector` growth:

| Strategy | Time (ms) | Speedup | Deep Copies | Moves |
|---|---:|---:|---:|---:|
| `CopyOnlyChunk` (deep copy) | 24.130 | 1.00x | 3,023 | 0 |
| `MovableChunk` (`noexcept` move) | **0.036** | **676.00x** | **0** | 3,023 |

---

## Common Pitfalls & When NOT to Use This

- **Missing `noexcept` on move constructor:** `std::vector` falls back to **copying** elements during reallocation if the move constructor is not `noexcept`. Always add `static_assert(std::is_nothrow_move_constructible_v<T>)`.
- **`return std::move(local);` inhibits NRVO:** Returning a local variable by name lets the compiler elide even the move; wrapping it in `std::move` blocks copy elision.
- **`std::move` on `const` silently copies:** `std::move(const_obj)` yields `const T&&`, which binds to `const T&` (the copy constructor).

---

## How to Diagnose Hidden Copies

1. **Instrument copy/move counters** or `= delete` the copy constructor temporarily in performance-critical pipeline types.
2. **Use `static_assert(std::is_nothrow_move_constructible_v<T>)`** on every resource-owning type stored in `std::vector`.

---

## Summary Comparison

| Criterion | `CopyOnlyChunk` | `MovableChunk` (`noexcept`) |
|---|---|---|
| Transfer complexity | $O(N)$ (`new` + `std::copy_n`) | **$O(1)$ (`std::exchange`)** |
| `std::vector` growth | Deep copies every element | **Moves every element (`std::move_if_noexcept`)** |
| 1,000-chunk pipeline time | 24.130 ms | **0.036 ms (676.00x faster)** |
| Deep copies executed | 3,023 | **0** |
