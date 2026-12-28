# SIMD Math & Batch 3D Point Transformations

## Table of Contents

1. [Overview](#overview)
2. [Horizontal AoS vs. Vertical SoA SIMD Lanes](#horizontal-aos-vs-vertical-soa-simd-lanes)
3. [Matrix Broadcast & Tail-Loop Design](#matrix-broadcast--tail-loop-design)
4. [Naive Approach: Scalar AoS & Un-vectorized SoA](#naive-approach-scalar-aos--un-vectorized-soa)
5. [Optimized Approach: Explicit SoA SIMD Intrinsics](#optimized-approach-explicit-soa-simd-intrinsics)
6. [Benchmark Results](#benchmark-results)
7. [Common Pitfalls](#common-pitfalls)
8. [Diagnostics & Profiling](#diagnostics--profiling)
9. [Summary](#summary)

---

## Overview

Transforming 100,000 3D points by a $4 \times 4$ affine matrix one float at a time leaves 75% (SSE2/NEON) to 87.5% (AVX2) of each CPU vector register idle. Packing coordinates as **Structure of Arrays (SoA)** lets a single instruction transform 4 or 8 points simultaneously.

This lesson compares three paths across 100,000 points x 100 iterations:

- `transform_points_aos_scalar`: Naive `Vec3{x, y, z}` scalar loop.
- `transform_points_soa_aligned_scalar`: Scalar SoA loop (shows how pointer aliasing blocks auto-vectorization under `-O2`).
- `transform_points_soa_simd`: Portable `#if defined(__AVX2__)` / `__SSE2__` / `__ARM_NEON` / scalar fallback intrinsics with clean tail handling.

---

## Horizontal AoS vs. Vertical SoA SIMD Lanes

```mermaid
flowchart LR
    A["AoS Vec3[]: [x0 y0 z0 | x1 y1 z1] -> needs shuffles/horizontal adds"] --> R1["Scalar / high shuffle overhead"]
    S["SoA: x[0..3], y[0..3], z[0..3]"] --> R2["__m128 SSE2 / float32x4_t NEON (4 points/instr)"]
    S --> R3["__m256 AVX2 (8 points/instr)"]
```

With SoA arrays, every `_mm_loadu_ps(ix + i)` loads 4 consecutive `x` values directly into one vector register, ready for pure vertical multiplies and adds with zero cross-lane shuffles.

---

## Matrix Broadcast & Tail-Loop Design

Before entering the loop, each matrix entry is broadcast ("splatted") into all lanes of a vector register (`_mm_set1_ps(m[0])`). After the main SIMD loop (`i + 4 <= count` or `i + 8 <= count`), a short scalar tail loop processes any remaining `count % width` elements so sizes like `100,003` or `7` produce exact results.

---

## Naive Approach: Scalar AoS & Un-vectorized SoA

```cpp
for (size_t i = 0; i < count; ++i) {
    const float px = in_pts[i].x, py = in_pts[i].y, pz = in_pts[i].z;
    out_pts[i].x = m[0] * px + m[1] * py + m[2] * pz + m[3];
    out_pts[i].y = m[4] * px + m[5] * py + m[6] * pz + m[7];
    out_pts[i].z = m[8] * px + m[9] * py + m[10] * pz + m[11];
}
```

Even in `transform_points_soa_aligned_scalar`, without `__restrict__` GCC `-O2` conservatively assumes `out_pts` could alias `in_pts`, preventing auto-vectorization and actually running slower (`27.27 ms`) than `AoS Scalar` (`9.99 ms`).

---

## Optimized Approach: Explicit SoA SIMD Intrinsics

```cpp
#elif defined(__SSE2__)
    const __m128 m00 = _mm_set1_ps(m[0]), m01 = _mm_set1_ps(m[1]), m02 = _mm_set1_ps(m[2]), m03 = _mm_set1_ps(m[3]);
    const __m128 m10 = _mm_set1_ps(m[4]), m11 = _mm_set1_ps(m[5]), m12 = _mm_set1_ps(m[6]), m13 = _mm_set1_ps(m[7]);
    const __m128 m20 = _mm_set1_ps(m[8]), m21 = _mm_set1_ps(m[9]), m22 = _mm_set1_ps(m[10]), m23 = _mm_set1_ps(m[11]);

    for (; i + 4 <= count; i += 4) {
        const __m128 px = _mm_loadu_ps(ix + i);
        const __m128 py = _mm_loadu_ps(iy + i);
        const __m128 pz = _mm_loadu_ps(iz + i);

        _mm_storeu_ps(ox + i, _mm_add_ps(_mm_add_ps(_mm_mul_ps(m00, px), _mm_mul_ps(m01, py)), _mm_add_ps(_mm_mul_ps(m02, pz), m03)));
        _mm_storeu_ps(oy + i, _mm_add_ps(_mm_add_ps(_mm_mul_ps(m10, px), _mm_mul_ps(m11, py)), _mm_add_ps(_mm_mul_ps(m12, pz), m13)));
        _mm_storeu_ps(oz + i, _mm_add_ps(_mm_add_ps(_mm_mul_ps(m20, px), _mm_mul_ps(m21, py)), _mm_add_ps(_mm_mul_ps(m22, pz), m23)));
    }
#endif
```

---

## Benchmark Results

Measured with `build/SimdMath_benchmark` (GCC 13.3 `-O2`, default x86-64 SSE2 4-lane backend, 100,000 points x 100 iters):

| Path | Time (ms) | Speedup vs AoS Scalar |
|---|---:|---:|
| `AoS Scalar` | 9.99 | 1.00x |
| `SoA Scalar` | 27.27 | 0.37x |
| `SoA SIMD` (`SSE2`, 4 lanes) | 4.30 | 2.33x |

---

## Common Pitfalls

1. **Horizontal adds on AoS data**: Packing `x, y, z` in one register forces expensive `_mm_hadd_ps` shuffles. Prefer SoA for batch math.
2. **Missing tail loop**: Stepping `i += 4` or `i += 8` without a trailing scalar loop either drops elements or reads past buffer bounds.
3. **AVX-to-SSE transition penalty**: Mixing 256-bit AVX2 instructions with legacy SSE code without `_mm256_zeroupper()` (emitted automatically by modern GCC/Clang) can stall older Intel CPUs.

---

## Diagnostics & Profiling

- **ASan/UBSan (`./scripts/check`)**: Confirms tail loops (`0`, `1`, `7`, `100,000`, `100,003`) never read or write out of bounds.
- **`objdump -d` / `-fopt-info-vec`**: Verify `mulps`/`addps` (SSE2) or `vmulps`/`vaddps` (AVX2) instructions are emitted.

---

## Summary

| Path | Register Width | Pointer Aliasing Risk | Time (100k x 100) |
|---|---|---|---:|
| `AoS Scalar` | 32-bit (1 lane) | Low | 9.99 ms |
| `SoA Scalar` | 32-bit (1 lane) | High without `__restrict__` | 27.27 ms |
| `SoA SIMD` (SSE2) | 128-bit (4 lanes) | Bypassed via intrinsics | 4.30 ms (`2.33x` / `6.34x`) |
