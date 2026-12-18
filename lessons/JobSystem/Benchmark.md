# JobSystem Benchmark Results

## Environment

- **Compiler**: GCC 13.3.0 (`-O3 -DNDEBUG`)
- **Executable**: `build/JobSystem_benchmark`
- **CPU**: AMD Ryzen 7 5800X (16 hardware threads)
- **Workload**: 200,000 `RigidBody` structs (32 bytes each, ~6.4 MB) x 50 frames

## Results

| Strategy | Time (ms) | vs 1-Thread | vs Chunked |
|---|---:|---:|---:|
| `FineMutexUpdater` (scaled from 5 frames) | 749.71 | 0.02x | 43.21x slower |
| `InterleavedStrideUpdater` | 72.11 | 0.23x | 4.16x slower |
| `SingleThreadUpdater` | 16.70 | 1.00x | 0.96x |
| `ChunkedJobSystem` (chunk = 2048) | 17.35 | 0.96x | 1.00x |

All four strategies produced identical position checksums.

## Analysis

1. **Per-entity mutex locking collapses throughput (`749.71 ms`, `43.21x` slower)**: Even with zero real contention when threads lock distinct elements, acquiring and releasing a `std::mutex` 10,000,000 times (`200k * 50`) dominates CPU time via atomic RMW instructions and memory fences.
2. **Interleaved stride destroys cache-line ownership (`72.11 ms`, `4.16x` slower than chunked)**: Thread `t` stepping `i = t, t + N, ...` places adjacent 32-byte `RigidBody` elements from different threads on the same 64-byte cache line, triggering MESI invalidation ping-pong across 16 threads.
3. **Chunked job system eliminates contention (`17.35 ms`)**: Giving each persistent worker contiguous 2,048-element (64 KB) ranges via a single `std::atomic<size_t>` counter cuts runtime by `4.16x` vs interleaved striding and `43.21x` vs fine-grained mutexes. At 200k lightweight bodies, 50 frame barriers across 16 threads (`~0.34 ms/frame` total) match single-threaded L2/L3 streaming (`16.70 ms`), illustrating Amdahl's synchronization floor for light kernels.
