# False Sharing (`alignas(64)` vs Local Accumulators)

> Eliminate 90x multithreaded slowdowns caused by independent per-thread writes bouncing a single 64-byte CPU cache line across cores.

## Table of Contents

- [What Is False Sharing?](#what-is-false-sharing)
- [Why Hardware Coherency Serializes Independent Writes](#why-hardware-coherency-serializes-independent-writes)
- [Two Ways to Fix It](#two-ways-to-fix-it)
- [Code Walkthrough](#code-walkthrough)
- [Common Pitfalls](#common-pitfalls)
- [Diagnostics & Verification](#diagnostics--verification)
- [Benchmark Summary](#benchmark-summary)
- [Key Takeaways](#key-takeaways)

## What Is False Sharing?

Threads do not need to touch the **same variable** to fight over hardware. CPU caches move and invalidate memory in fixed 64-byte blocks called **cache lines**. When Thread 0 updates `counters[0]` and Thread 1 updates `counters[1]`, both `uint64_t` integers live side by side inside the exact same 64-byte cache line.

From C++'s perspective there is zero data race—each thread owns a unique array slot. From the CPU's perspective, both cores are fighting for exclusive ownership of the same cache line on every write.

```mermaid
flowchart LR
    subgraph Packed["Packed Counters (False Sharing)"]
        direction LR
        T0["Core 0: counters[0]"] -- "invalidates line" --> CL["Single 64B Cache Line"]
        T1["Core 1: counters[1]"] -- "invalidates line" --> CL
    end
    subgraph Aligned["Aligned / Local (No Contention)"]
        direction LR
        A0["Core 0: slot[0]"] --> L0["Cache Line 0 (64B)"]
        A1["Core 1: slot[1]"] --> L1["Cache Line 1 (64B)"]
    end
```

## Why Hardware Coherency Serializes Independent Writes

Under MESI/MOESI cache coherency:

1. Core 0 requests the cache line in **Modified (M)** state to write `counters[0]`.
2. Every other core holding that line transitions to **Invalid (I)**.
3. Core 1 tries to write `counters[1]`, misses L1, stalls waiting for the line to bounce over the interconnect from Core 0, and invalidates Core 0 in return.
4. Repeat 10,000,000 times per core across 8 cores.

## Two Ways to Fix It

1. **Cache-line padding (`alignas(64)`)**: Place each thread's writable slot in a struct aligned to 64 bytes (`AlignedSlot`) so neighboring elements occupy separate cache lines.
2. **Thread-local accumulators**: Keep the hot counter in a local variable (CPU register) during the loop and write the final result to the shared array **once** after the loop finishes.

## Code Walkthrough

In `lessons/FalseSharing/include/false_sharing.hpp`:

```cpp
struct alignas(64) AlignedSlot {
    std::uint64_t value = 0;
};

static_assert(sizeof(AlignedSlot) == 64);
```

- `run_packed_counters(threads, iters)`: Allocates `std::vector<std::uint64_t>(threads)` where 8 counters share one 64-byte line.
- `run_aligned_counters(threads, iters)`: Allocates `std::vector<AlignedSlot>(threads)` guaranteeing each element address is separated by at least 64 bytes.
- `run_local_accumulators(threads, iters)`: Accumulates into a local `std::uint64_t sum = 0` inside each thread and stores into `counters[t]` once at the end.

## Common Pitfalls

1. **Confusing false sharing with a data race**: Sanitizers (TSan) report zero bugs on `PackedCounters` because each thread accesses a distinct index. You only catch false sharing with profiling or hardware counters.
2. **Using `std::atomic` on packed slots**: Replacing plain integers with `std::atomic<uint64_t>` does not fix false sharing—it still forces cache-line invalidation on every write.
3. **Hardcoding `64` bytes on every architecture**: Some CPUs (such as Apple Silicon M-series) use 128-byte cache lines. In portable C++17+ code, prefer `std::hardware_destructive_interference_size` when available (note that some toolchains warn about ABI stability).
4. **Keeping per-thread accumulators on a shared struct**: Writing directly to `state.thread_stats[id].hits++` inside a tight loop reintroduces false sharing even without atomics or mutexes.

## Diagnostics & Verification

Run the sanitizer-enabled test suite (verifies `sizeof(AlignedSlot) == 64`, address spacing `>= 64`, and parity for 4 and 8 threads) and the Release benchmark:

```bash
./scripts/check
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target FalseSharing_benchmark -j
./build/FalseSharing_benchmark
```

On Linux, you can also confirm cache-line bouncing directly with hardware counters:

```bash
perf stat -e cache-misses,L1-dcache-load-misses ./build/FalseSharing_benchmark
```

## Benchmark Summary

AMD Ryzen 7 5800X, 8 threads × 10,000,000 iterations (`80,000,000` total increments):

| Approach | Time (ms) | Sum | Speedup |
|---|---:|---:|---:|
| `PackedCounters` | 609.52 | 80000000 | 1.00x |
| `AlignedCounters` | 6.73 | 80000000 | **90.63x** |
| `LocalAccumulators` | 6.68 | 80000000 | **91.20x** |

## Key Takeaways

- Never let multiple threads write to distinct hot variables inside the same 64-byte cache line.
- Prefer thread-local accumulators first: they require no padding memory and run in CPU registers (`91.20x` speedup).
- When threads must share a mutable array continuously (such as ring-buffer cursors or atomic counters), pad each slot to a full cache line (`alignas(64)`, `90.63x` speedup).
