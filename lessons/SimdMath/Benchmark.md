# SimdMath Benchmark Results

## Environment

- **Compiler**: GCC 13.3.0 (`-O2 -Wall -Wextra -Wpedantic -Werror`, default x86-64 **SSE2 4-lane** backend)
- **Executable**: `build/SimdMath_benchmark`
- **Workload**: 100,000 3D points transformed by a $4 \times 4$ affine matrix x 100 iterations

## Results

| Path | Time (ms) | Speedup vs AoS Scalar |
|---|---:|---:|
| `AoS Scalar` | 9.99 | 1.00x |
| `SoA Scalar` | 27.27 | 0.37x |
| `SoA SIMD` (`SSE2`, 4 lanes) | 4.30 | 2.33x |

All paths produce matching coordinates within `1e-5f` (including non-multiple-of-8 tail sizes like `100,003`).

## Analysis

1. **Explicit SSE2 intrinsics (`4.30 ms`, `2.33x` faster than AoS scalar)**: Hoisting matrix coefficients into `__m128` registers via `_mm_set1_ps` and processing 4 `x`/`y`/`z` coordinates per loop iteration eliminates scalar latency bottlenecks and avoids horizontal AoS shuffles.
2. **Why `SoA Scalar` lagged at `27.27 ms`**: Without `__restrict__` or explicit local hoisting, GCC `-O2` conservatively assumes `out_pts` could alias `in_pts` or `mat`, inhibiting auto-vectorization and forcing extra reloads across 6 separate streams. Explicit SIMD intrinsics eliminate that ambiguity cleanly.
