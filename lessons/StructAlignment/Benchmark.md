# StructAlignment Benchmark

## Environment
- Compiler: `g++ 13.3.0` (`-std=c++20 -O2`), CMake Release build (`./build/StructAlignment_benchmark`)
- Workload: 100,000 entities updated across 500 frames

## Results

| Layout | `sizeof` (B) | Footprint (100k) | Time (ms) | Speedup | Checksum |
|---|---:|---:|---:|---:|---:|
| `PaddedEntity` (interleaved + cold) | 120 | 11.44 MB | 94.136 | 1.00x | 38370534.0 |
| `CompactEntity` (alignment-sorted) | 104 | 9.92 MB | 88.042 | 1.07x | 38370534.0 |
| `HotEntity` (hot/cold split) | **24** | **2.29 MB** | **54.856** | **1.72x** | 38370534.0 |

## Key Takeaways
- Reordering members by descending alignment (`CompactEntity`) removes 16 bytes of invisible padding (`104 B` vs `120 B`) with zero code logic changes.
- Splitting rarely touched cold metadata (`ColdEntity`) out of the hot physics loop (`HotEntity`: `24 B`, **80.0% smaller**) shrinks the working set from `11.44 MB` to `2.29 MB` and speeds up traversal by **1.72x** (`54.856 ms` vs `94.136 ms`).
