# Chunked Job System & False Sharing

## Table of Contents

1. [Overview](#overview)
2. [Why Naive Parallelism Fails on Small Structs](#why-naive-parallelism-fails-on-small-structs)
3. [Data Model & Integration Step](#data-model--integration-step)
4. [Anti-Patterns: Fine-Grained Mutexes & Interleaved Striding](#anti-patterns-fine-grained-mutexes--interleaved-striding)
5. [Optimized Design: Persistent Worker Pool & Contiguous Chunks](#optimized-design-persistent-worker-pool--contiguous-chunks)
6. [Benchmark Results](#benchmark-results)
7. [Common Pitfalls](#common-pitfalls)
8. [Diagnostics & Profiling](#diagnostics--profiling)
9. [Summary](#summary)

---

## Overview

Parallelizing a physics or entity update loop in C++ requires more than spawning `std::thread` workers. Per-entity locking adds millions of atomic memory barriers, spawning threads per frame burns OS scheduling time, and interleaved index assignment (`i += num_threads`) causes **false sharing** across 64-byte CPU cache lines.

This lesson compares four strategies across 200,000 `RigidBody` structs (32 bytes each) simulated for 50 frames on 16 hardware threads:

- `update_single_thread`: Baseline sequential loop.
- `update_fine_mutex`: Per-element `std::mutex` locking.
- `update_interleaved_stride`: Per-frame threads striding by `thread_count`.
- `ChunkedJobSystem`: Persistent worker thread pool pulling contiguous 2,048-element chunks from an atomic counter.

---

## Why Naive Parallelism Fails on Small Structs

A 32-byte `RigidBody` packs two bodies into every 64-byte CPU cache line. When threads interleave (`thread 0` handles `0, 16, 32...` while `thread 1` handles `1, 17, 33...`), adjacent bodies written by different cores share the same cache line.

```mermaid
flowchart LR
    subgraph Line["64-Byte Cache Line (bodies[0] + bodies[1])"]
        B0["bodies[0] (32 B)"]
        B1["bodies[1] (32 B)"]
    end
    T0["Worker 0"] -- "Interleaved write -> invalidates Worker 1" --> B0
    T1["Worker 1"] -- "Interleaved write -> invalidates Worker 0" --> B1
    Q["Atomic Chunk Counter (next_chunk_)"] --> C0["Worker 0: [0..2047] (64 KB)"]
    Q --> C1["Worker 1: [2048..4095] (64 KB)"]
```

With `ChunkedJobSystem`, each worker atomically claims a 2,048-element slice (`64 KB = 1,024` cache lines) using `next_chunk_.fetch_add(1, std::memory_order_relaxed)`, giving each core exclusive cache-line ownership and sequential hardware prefetching.

---

## Data Model & Integration Step

Every body is a 32-byte POD-like struct (`8 * float`) updated by `step_body`:

```cpp
struct RigidBody {
    float x{}, y{}, z{}, vx{}, vy{}, vz{};
    float drag{0.995f};
    uint32_t active{1};
};

inline void step_body(RigidBody& b, float dt) noexcept {
    if (b.active == 0) return;
    b.vx *= b.drag;
    b.vy *= b.drag;
    b.vz *= b.drag;
    b.x += b.vx * dt;
    b.y += b.vy * dt;
    b.z += b.vz * dt;
}
```

---

## Anti-Patterns: Fine-Grained Mutexes & Interleaved Striding

1. **Per-element `std::mutex` (`update_fine_mutex`)**:
   Acquiring and releasing a mutex per entity executes 200,000 atomic read-modify-write operations per frame (10,000,000 across 50 frames), costing `749.71 ms` (`43x` slower than sequential).
2. **Interleaved striding (`update_interleaved_stride`)**:
   Assigning `i = t; i < n; i += threads` spawns threads each frame and forces neighboring 32-byte bodies onto shared cache lines across cores, taking `72.11 ms` (`4.3x` slower than single-threaded).

---

## Optimized Design: Persistent Worker Pool & Contiguous Chunks

`ChunkedJobSystem` creates `num_workers_` persistent threads once in its constructor and coordinates frames via a generation counter (`generation_`) and an atomic chunk index (`next_chunk_`):

```cpp
template <typename Fn>
void parallel_for(size_t count, size_t chunk_size, Fn&& fn) {
    if (count == 0) return;
    const size_t eff_chunk = std::max<size_t>(1, chunk_size);
    const size_t num_chunks = (count + eff_chunk - 1) / eff_chunk;
    auto job = [&](size_t begin, size_t end) { fn(begin, end); };
    std::function<void(size_t, size_t)> erased(job);
    {
        std::lock_guard<std::mutex> lock(wake_mtx_);
        current_fn_ = &erased;
        total_count_ = count;
        chunk_size_ = eff_chunk;
        num_chunks_ = num_chunks;
        next_chunk_.store(0, std::memory_order_relaxed);
        active_workers_.store(num_workers_, std::memory_order_relaxed);
        ++generation_;
    }
    wake_cv_.notify_all();

    std::unique_lock<std::mutex> done_lock(done_mtx_);
    done_cv_.wait(done_lock, [this]() {
        return active_workers_.load(std::memory_order_acquire) == 0;
    });
}
```

Each worker loops on `next_chunk_.fetch_add(1, std::memory_order_relaxed)` until all chunks are claimed, executes `(*fn)(begin, end)` sequentially over `[begin, end)`, and notifies `done_cv_` when `active_workers_` reaches zero.

---

## Benchmark Results

Measured with `JobSystem_benchmark` (GCC 13.3 `-O3`, 200,000 entities x 50 frames, 16 threads):

| Strategy | Time (ms) | vs 1-Thread | vs Chunked |
|---|---:|---:|---:|
| `FineMutexUpdater` (scaled) | 749.71 | 0.02x | 43.21x slower |
| `InterleavedStrideUpdater` | 72.11 | 0.23x | 4.16x slower |
| `SingleThreadUpdater` | 16.70 | 1.00x | 0.96x |
| `ChunkedJobSystem` (2048) | 17.35 | 0.96x | 1.00x |

---

## Common Pitfalls

1. **Spawning `std::thread` every frame**: Thread creation/destruction costs tens of microseconds per thread; always reuse a persistent worker pool.
2. **Parallelizing tiny kernels**: When the per-frame work takes only ~0.33 ms on 1 thread (`16.70 ms / 50`), condition-variable wakeups and barrier waits match the compute time. Parallelize coarser passes or heavier per-entity math.
3. **Forgetting `join()` in the destructor**: Set `stop_ = true` under the mutex, call `notify_all()`, and join every worker before destroying shared state.

---

## Diagnostics & Profiling

- **ThreadSanitizer (`-fsanitize=thread`)**: Verify `next_chunk_`, `active_workers_`, and `generation_` synchronization has zero data races.
- **`perf c2c` / `perf stat` (Linux)**: Measure cache-to-cache HITM (Hit Modified) events to distinguish false sharing (`InterleavedStrideUpdater`) from clean chunked access (`ChunkedJobSystem`).
- **ASan/UBSan (`./scripts/check`)**: Validates bounds and lifetime safety across all edge cases (empty inputs, prime sizes, chunk boundaries).

---

## Summary

| Strategy | Locking / Sync | Cache Locality | Result (50 frames) |
|---|---|---|---|
| `FineMutexUpdater` | Per-entity mutex | Destroyed by lock traffic | 749.71 ms |
| `InterleavedStrideUpdater` | Per-frame thread spawn | Severe false sharing | 72.11 ms |
| `SingleThreadUpdater` | None | Sequential L1/L2 prefetch | 16.70 ms |
| `ChunkedJobSystem` (2048) | Persistent pool + atomic chunking | Private 64 KB chunks | 17.35 ms (`4.16x` vs interleaved) |
