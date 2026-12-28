# IntrusiveList Benchmark Results

## Environment

- **Compiler**: GCC 13.3.0 (`-O2 -Wall -Wextra -Wpedantic -Werror`)
- **Executable**: `build/IntrusiveList_benchmark`
- **Workload**: 50,000 elements, 50,000 random erase + re-insert operations preserving logical order

## Results

| Structure | Time (ms) | Speedup vs `std::list` | Speedup vs `std::vector::erase` |
|---|---:|---:|---:|
| `VectorOrderQueue` (scaled from 5,000 ops) | 449.74 | - | 1.00x |
| `StdListQueue` (`std::list` + iterator table) | 4.69 | 1.00x | 95.89x |
| `IntrusiveArenaList` (contiguous arena + free-list) | 0.52 | 9.07x | 869.25x |

## Analysis

1. **`std::vector::erase` (`449.74 ms`)**: Finding an arbitrary element takes $O(n)$ and shifting trailing elements via `memmove` takes another $O(n)$. Preserving order at 50k elements collapses throughput.
2. **`std::list` (`4.69 ms`)**: Storing external iterators gives $O(1)$ unlink, but every push/erase hits `malloc`/`free` for a separate heap node and scatters links across memory.
3. **`IntrusiveArenaList` (`0.52 ms`, `9.07x` vs `std::list`, `869.25x` vs `std::vector::erase`)**: Embedding `prev`/`next` 32-bit indices inside a pre-allocated contiguous `std::vector<Node>` arena recycles unlinked slots through an embedded free-list with zero heap allocations after construction.
