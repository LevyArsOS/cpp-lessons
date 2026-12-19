# SpatialGrid Benchmark Results

## Environment

- **Compiler**: GCC 13.3.0 (`-O2 -Wall -Wextra -Wpedantic -Werror`)
- **Executable**: `build/SpatialGrid_benchmark`
- **Workload**: 10,000 `Circle2D` structs (`1500x1500` arena, `75x75` grid with `cell_size = 20.0`) x 10 frames

## Results

| Strategy | Time (ms) | Speedup vs BruteForce | Pairs |
|---|---:|---:|---:|
| `BruteForce` | 440.99 | 1.00x | 8,540 |
| `VectorCellGrid` (`vector<vector<uint32_t>>`) | 14.71 | 29.99x | 8,540 |
| `FlatSpatialGrid` (prefix-sum flat arrays) | 13.77 | 32.02x | 8,540 |

All three strategies produced identical pair counts (`8,540`) and checksums (`2893896056446`).

## Analysis

1. **Quadratic brute force (`440.99 ms`)**: Evaluates $\frac{10000 \times 9999}{2} = 49,995,000$ checks per frame (nearly 500M across 10 frames).
2. **Per-cell `std::vector` grid (`14.71 ms`, `29.99x`)**: Eliminates distant pair checks, but scatters 5,625 separate `std::vector<uint32_t>` heap buffers across memory, causing pointer chasing when scanning $3 \times 3$ neighbor cells.
3. **Flat prefix-sum grid (`13.77 ms`, `32.02x`)**: Packs all entity indices into a single contiguous `sorted_entities_` buffer indexed by `cell_offsets_[cell] .. cell_offsets_[cell + 1]`, eliminating per-cell heap buffers and achieving zero per-frame heap allocations.
