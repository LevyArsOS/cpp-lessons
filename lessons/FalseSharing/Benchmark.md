# False Sharing Benchmark

Measuring cache-line ping-pong across 8 worker threads each incrementing their own distinct counter 10,000,000 times (`80,000,000` total increments).

## Environment

- **CPU**: AMD Ryzen 7 5800X (8 physical / 16 logical cores, 64-byte cache lines)
- **OS**: Linux Ubuntu 24.04.4 LTS
- **Build**: CMake Release (`-DCMAKE_BUILD_TYPE=Release`)
- **Command**: `./build/FalseSharing_benchmark`

## Results

| Approach | Time (ms) | Total Sum | Speedup vs Packed |
|---|---:|---:|---:|
| `PackedCounters` | 609.52 | 80000000 | 1.00x |
| `AlignedCounters` (`alignas(64)`) | 6.73 | 80000000 | **90.63x** |
| `LocalAccumulators` | 6.68 | 80000000 | **91.20x** |

## Analysis

- **Same work, zero shared logical state**: All three runs execute the exact same `80,000,000` increments and produce the exact same sum (`80000000`).
- **Cache-coherency bottleneck**: In `PackedCounters`, all 8 `uint64_t` values (`64` bytes total) fit inside a **single** 64-byte cache line. Every write from one core invalidates that cache line in every other core's L1 cache via MESI/MOESI coherency traffic, serializing execution into `609.52 ms`.
- **Padding and local accumulation erase the stall**: Spacing each counter onto its own 64-byte cache line (`alignas(64) AlignedSlot`) cuts runtime to `6.73 ms` (`90.63x` faster). Accumulating in a thread-local register variable and writing back once finishes in `6.68 ms` (`91.20x` faster) while using zero extra padding bytes.
