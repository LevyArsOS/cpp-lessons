# Struct Alignment, Padding Elimination, & Hot/Cold Splitting in C++20

## Table of Contents

- [Introduction](#introduction)
- [What Actually Happens Under the Hood?](#what-actually-happens-under-the-hood)
- [Step-by-Step Code Walkthrough](#step-by-step-code-walkthrough)
  - [1. `PaddedEntity` (120 Bytes)](#1-paddedentity-120-bytes)
  - [2. `CompactEntity` (104 Bytes, Alignment-Sorted)](#2-compactentity-104-bytes-alignment-sorted)
  - [3. `HotEntity` + `ColdEntity` (24 Bytes Hot)](#3-hotentity--coldentity-24-bytes-hot)
- [Benchmark Results](#benchmark-results)
- [Common Pitfalls & When NOT to Use This](#common-pitfalls--when-not-to-use-this)
- [How to Diagnose Struct Padding](#how-to-diagnose-struct-padding)
- [Summary Comparison](#summary-comparison)

---

## Introduction

C++ compilers insert invisible **padding bytes** between struct members so each field sits at an address divisible by its natural alignment (`alignof(double) == 8`, `alignof(int32_t) == 4`), and round total `sizeof(T)` up to a multiple of the struct's largest alignment. Interleaving 1-byte booleans with 8-byte doubles wastes memory and evicts hot fields from 64-byte CPU cache lines.

This lesson compares an interleaved `PaddedEntity` (`120 B`), an alignment-sorted `CompactEntity` (`104 B`), and a hot/cold split `HotEntity` (`24 B`) across **100,000 entities x 500 frames**.

---

## What Actually Happens Under the Hood?

1. **Member Alignment Rules:** In `PaddedEntity`, `bool active` (offset 0) is followed by `double x` (offset 8), inserting **7 wasted padding bytes**. Repeating this across `uint8_t team`, `bool dirty`, and `int16_t flags` wastes 16 bytes compared to `CompactEntity`.
2. **Cache-Line Occupancy:** Even after sorting, embedding 64 bytes of cold metadata inside `CompactEntity` (`104 B`) means fewer than one entity fits per 64-byte cache line. Splitting `HotEntity` (`24 B`) packs **2.67 hot entities per cache line**, fitting 100,000 entities in `2.29 MB` (inside L3 cache!).

| Field Group | `PaddedEntity` Offset | `CompactEntity` Offset |
|---|---:|---:|
| `x`, `y`, `id` (8-byte aligned) | Scattered (`8`, `24`, `40`) | `0`, `8`, `16` |
| `health`, `flags`, `team`, `tag`, `active`, `dirty` | Interleaved with 16 B padding | `24..33` (0 internal padding) |

```mermaid
flowchart LR
    subgraph Padded["PaddedEntity (120 B = 11.44 MB / 100k)"]
        P1["bool + 7B pad + double + uint8 + 7B pad + ... + 64B cold"] --> P2["< 1 entity / 64B cache line"]
    end

    subgraph Compact["CompactEntity (104 B = 9.92 MB / 100k)"]
        C1["Sorted 8B -> 4B -> 2B -> 1B + 64B cold"] --> C2["0 internal padding"]
    end

    subgraph Hot["HotEntity (24 B = 2.29 MB / 100k)"]
        H1["x, y, health, active, dirty, flags only"] --> H2["2.67 entities / 64B cache line (1.72x faster)"]
    end
```

---

## Step-by-Step Code Walkthrough

### 1. `PaddedEntity` (120 Bytes)

In [struct_alignment.hpp](../include/struct_alignment.hpp), `PaddedEntity` interleaves `bool`, `double`, `uint8_t`, `int32_t`, `uint64_t`, and `int16_t` alongside `std::array<uint8_t, 64> cold_metadata`.

### 2. `CompactEntity` (104 Bytes, Alignment-Sorted)

Sorting the exact same fields by descending alignment (`8 -> 4 -> 2 -> 1`) eliminates all internal gaps (`offsetof(CompactEntity, x) == 0`, `y == 8`, `id == 16`, `health == 24`, `flags == 28`, `team == 30`, `tag == 31`, `active == 32`, `dirty == 33`).

### 3. `HotEntity` + `ColdEntity` (24 Bytes Hot)

Moving `id`, `team`, `tag`, and `cold_metadata` into `ColdEntity` shrinks `HotEntity` to **24 bytes**, keeping the per-frame update loop (`update_entities`) 100% focused on hot physics fields.

---

## Benchmark Results

Measured with `./build/StructAlignment_benchmark` (`g++ 13.3.0 -std=c++20 -O2`) over 100,000 entities x 500 frames:

| Layout | `sizeof` (B) | Footprint (100k) | Time (ms) | Speedup |
|---|---:|---:|---:|---:|
| `PaddedEntity` | 120 | 11.44 MB | 94.136 | 1.00x |
| `CompactEntity` | 104 | 9.92 MB | 88.042 | 1.07x |
| `HotEntity` (hot/cold split) | **24** | **2.29 MB** | **54.856** | **1.72x** |

---

## Common Pitfalls & When NOT to Use This

- **NEVER use `#pragma pack(1)` on in-memory simulation structs:** Packed structs generate unaligned memory loads, break atomic operations, and cause UBSan failures. Always reorder members instead.
- **Do NOT split cold fields if every frame reads them:** If a loop touches both `HotEntity` and `ColdEntity` on every entity, two separate array lookups add latency.

---

## How to Diagnose Struct Padding

1. **Use `static_assert(sizeof(T) == ...)` and `offsetof(T, member)`** in unit tests to catch accidental padding regressions.
2. **Compile with `-Wpadded`** or inspect layout with `pahole` to visualize exact hole offsets.

---

## Summary Comparison

| Criterion | `PaddedEntity` | `CompactEntity` | `HotEntity` (Hot/Cold Split) |
|---|---|---|---|
| `sizeof(Entity)` | 120 B | 104 B (-13.3%) | **24 B (-80.0%)** |
| 100k array footprint | 11.44 MB | 9.92 MB | **2.29 MB** |
| 500-frame update time | 94.136 ms | 88.042 ms (1.07x) | **54.856 ms (1.72x)** |
| Portability | Standard C++20 | Standard C++20 | Standard C++20 |
