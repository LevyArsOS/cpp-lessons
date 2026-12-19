# MoveSemantics Benchmark

## Environment
- Compiler: `g++ 13.3.0` (`-std=c++20 -O2`), CMake Release build (`./build/MoveSemantics_benchmark`)
- Workload: 1,000 `NavMeshChunk` transfers (`1,024` `Waypoint` structs = 16 KB each) into a growing `std::vector`

## Results

| Strategy | Time (ms) | Speedup | Deep Copies | Moves | Checksum |
|---|---:|---:|---:|---:|---:|
| `CopyOnlyChunk` (deep copy) | 24.130 | 1.00x | 3,023 | 0 | 1085040.0 |
| `MovableChunk` (`noexcept` move) | **0.036** | **676.00x** | **0** | 3,023 | 1085040.0 |

## Key Takeaways
- Without `noexcept` move semantics, transferring 1,000 chunks into a growing `std::vector` triggers **3,023 deep 16 KB heap allocations + `std::copy_n` operations** (`24.130 ms`).
- Implementing a `noexcept` Rule-of-5 move constructor/assignment steals the raw `Waypoint*` pointer in $O(1)$ (`std::exchange`), dropping total time to **0.036 ms** (**676.00x faster**) with **0 deep copies**.
