# Flat Spatial Grid & Prefix-Sum Partitioning

## Table of Contents

1. [Overview](#overview)
2. [Why `vector<vector<T>>` Grids Waste Cache](#why-vectorvectort-grids-waste-cache)
3. [Prefix-Sum Flat Grid Architecture](#prefix-sum-flat-grid-architecture)
4. [Naive Approaches: Brute Force & `VectorCellGrid`](#naive-approaches-brute-force--vectorcellgrid)
5. [Optimized Design: `FlatSpatialGrid`](#optimized-design-flatspatialgrid)
6. [Benchmark Results](#benchmark-results)
7. [Common Pitfalls](#common-pitfalls)
8. [Diagnostics & Profiling](#diagnostics--profiling)
9. [Summary](#summary)

---

## Overview

Checking all pairs of $N = 10,000$ moving 2D circles requires $49,995,000$ distance checks per frame. A common fix stores `std::vector<uint32_t>` in every grid cell, but thousands of separate heap vectors scatter memory across the heap and cause pointer chasing during $3 \times 3$ neighbor queries.

This lesson compares three approaches across 10,000 circles x 10 frames:

- `find_collisions_brute_force`: Nested $O(n^2)$ loop.
- `VectorCellGrid`: `std::vector<std::vector<uint32_t>>` cleared and refilled every frame.
- `FlatSpatialGrid`: Counting-sort prefix-sum layout over flat pre-allocated `std::vector<uint32_t>` buffers with zero per-frame heap allocations.

---

## Why `vector<vector<T>>` Grids Waste Cache

In `VectorCellGrid`, a $75 \times 75$ grid owns 5,625 independent `std::vector<uint32_t>` objects. Each non-empty cell points to its own heap allocation, so reading a $3 \times 3$ neighborhood jumps across 9 unrelated heap addresses.

---

## Prefix-Sum Flat Grid Architecture

`FlatSpatialGrid` stores all entity indices in one contiguous array (`sorted_entities_`), partitioned by `cell_offsets_`:

```mermaid
flowchart LR
    C["Pass 1: Count bodies per cell -> cell_counts_[cell]++"] --> P["Pass 2: Prefix sum -> cell_offsets_[cell]"]
    P --> S["Pass 3: Scatter body i -> sorted_entities_[write_cursors_[cell]++]"]
    S --> Q["Query 3x3: iterate sorted_entities_[begin..end) sequentially"]
```

Because `sorted_entities_` is contiguous, scanning all entities in a cell streams sequentially through L1 cache with zero indirection.

---

## Naive Approaches: Brute Force & `VectorCellGrid`

1. **Brute force**: Simple nested loop (`440.99 ms` for 10 frames), bottlenecked by $O(n^2)$ pair count.
2. **`VectorCellGrid`**: Calls `c.clear()` on 5,625 vectors and `push_back()` per entity (`14.71 ms`), still paying per-cell pointer indirection and initial heap fragmentation.

---

## Optimized Design: `FlatSpatialGrid`

```cpp
void rebuild(std::span<const Circle2D> bodies) {
    std::fill(cell_counts_.begin(), cell_counts_.end(), 0);
    for (size_t i = 0; i < bodies.size(); ++i) {
        const int cx = clamp_coord(static_cast<int>(std::floor(bodies[i].x * inv_cell_size_)), cols_);
        const int cy = clamp_coord(static_cast<int>(std::floor(bodies[i].y * inv_cell_size_)), rows_);
        const uint32_t cell = static_cast<uint32_t>(cy * cols_ + cx);
        entity_cells_[i] = cell;
        ++cell_counts_[cell];
    }

    uint32_t running = 0;
    for (size_t c = 0; c < cell_counts_.size(); ++c) {
        cell_offsets_[c] = running;
        write_cursors_[c] = running;
        running += cell_counts_[c];
    }
    cell_offsets_[cell_counts_.size()] = running;

    for (uint32_t i = 0; i < static_cast<uint32_t>(bodies.size()); ++i) {
        sorted_entities_[write_cursors_[entity_cells_[i]]++] = i;
    }
}
```

During `query_pairs`, each body `i` scans `cell_offsets_[cell] .. cell_offsets_[cell + 1]` across its clamped $3 \times 3$ window and only checks `j > i` to emit each colliding pair once.

---

## Benchmark Results

Measured with `build/SpatialGrid_benchmark` (GCC 13.3 `-O2`, 10,000 bodies x 10 frames):

| Strategy | Time (ms) | Speedup | Pairs |
|---|---:|---:|---:|
| `BruteForce` | 440.99 | 1.00x | 8,540 |
| `VectorCellGrid` | 14.71 | 29.99x | 8,540 |
| `FlatSpatialGrid` | 13.77 | 32.02x | 8,540 |

---

## Common Pitfalls

1. **Oversized entities (`radius > cell_size / 2`)**: A $3 \times 3$ search assumes every circle fits within one cell radius margin; larger bodies need a wider cell stencil or multi-cell insertion.
2. **Unclamped world coordinates**: Bodies leaving `[0, world_size)` produce negative or out-of-bounds cell indices unless clamped to `[0, cols - 1]` and `[0, rows - 1]`.
3. **Dense clustering**: If thousands of entities stack in one cell, that cell's `[begin, end)` range degrades locally to $O(k^2)$.

---

## Diagnostics & Profiling

- **ASan/UBSan (`./scripts/check`)**: Verifies `cell_offsets_` and `sorted_entities_` indexing stays in bounds on empty, edge, and 10k-body inputs.
- **Allocation tracking**: All five `std::vector` buffers in `FlatSpatialGrid` are sized once in the constructor; `rebuild()` and `query_pairs()` perform zero heap allocations.

---

## Summary

| Strategy | Memory Layout | Per-Frame Allocs | Time (10k x 10 frames) |
|---|---|---|---|
| `BruteForce` | Flat `Circle2D[]` | 0 | 440.99 ms |
| `VectorCellGrid` | 5,625 separate `std::vector`s | 0 after warmup | 14.71 ms (`29.99x`) |
| `FlatSpatialGrid` | Single contiguous `sorted_entities_` | 0 | 13.77 ms (`32.02x`) |
