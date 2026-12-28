#pragma once

#include <cstddef>
#include <vector>

#if defined(__AVX2__) || defined(__SSE2__)
#include <immintrin.h>
#elif defined(__ARM_NEON)
#include <arm_neon.h>
#endif

namespace cpp_lessons::simd_math {

struct Vec3 {
    float x{};
    float y{};
    float z{};
};

/// Row-major 4x4 affine matrix (last row assumed [0, 0, 0, 1]).
struct Mat4 {
    float m[16]{};

    static Mat4 sample_affine() noexcept {
        Mat4 mat{};
        mat.m[0] = 0.866f;  mat.m[1] = -0.5f;  mat.m[2] = 0.1f;   mat.m[3] = 12.5f;
        mat.m[4] = 0.5f;    mat.m[5] = 0.866f; mat.m[6] = -0.2f;  mat.m[7] = -4.25f;
        mat.m[8] = -0.1f;   mat.m[9] = 0.2f;   mat.m[10] = 0.95f; mat.m[11] = 7.75f;
        mat.m[15] = 1.0f;
        return mat;
    }
};

struct SoaPoints {
    std::vector<float> x;
    std::vector<float> y;
    std::vector<float> z;

    explicit SoaPoints(size_t n = 0) : x(n), y(n), z(n) {}
    [[nodiscard]] size_t size() const noexcept { return x.size(); }
};

/// Baseline: scalar Array-of-Structures transformation.
inline void transform_points_aos_scalar(
    const Vec3* in_pts, Vec3* out_pts, size_t count, const Mat4& mat) noexcept {
    const float* m = mat.m;
    for (size_t i = 0; i < count; ++i) {
        const float px = in_pts[i].x;
        const float py = in_pts[i].y;
        const float pz = in_pts[i].z;
        out_pts[i].x = m[0] * px + m[1] * py + m[2] * pz + m[3];
        out_pts[i].y = m[4] * px + m[5] * py + m[6] * pz + m[7];
        out_pts[i].z = m[8] * px + m[9] * py + m[10] * pz + m[11];
    }
}

/// Scalar Structure-of-Arrays transformation (cache-friendly baseline).
inline void transform_points_soa_aligned_scalar(
    const SoaPoints& in_pts, SoaPoints& out_pts, const Mat4& mat) noexcept {
    const float* m = mat.m;
    const size_t count = in_pts.size();
    for (size_t i = 0; i < count; ++i) {
        const float px = in_pts.x[i];
        const float py = in_pts.y[i];
        const float pz = in_pts.z[i];
        out_pts.x[i] = m[0] * px + m[1] * py + m[2] * pz + m[3];
        out_pts.y[i] = m[4] * px + m[5] * py + m[6] * pz + m[7];
        out_pts.z[i] = m[8] * px + m[9] * py + m[10] * pz + m[11];
    }
}

/// Portable SIMD SoA transformation (AVX2 / SSE2 / ARM NEON / scalar fallback).
inline void transform_points_soa_simd(
    const SoaPoints& in_pts, SoaPoints& out_pts, const Mat4& mat) noexcept {
    const float* m = mat.m;
    const float* ix = in_pts.x.data();
    const float* iy = in_pts.y.data();
    const float* iz = in_pts.z.data();
    float* ox = out_pts.x.data();
    float* oy = out_pts.y.data();
    float* oz = out_pts.z.data();
    const size_t count = in_pts.size();
    size_t i = 0;

#if defined(__AVX2__)
    const __m256 m00 = _mm256_set1_ps(m[0]),  m01 = _mm256_set1_ps(m[1]),  m02 = _mm256_set1_ps(m[2]),  m03 = _mm256_set1_ps(m[3]);
    const __m256 m10 = _mm256_set1_ps(m[4]),  m11 = _mm256_set1_ps(m[5]),  m12 = _mm256_set1_ps(m[6]),  m13 = _mm256_set1_ps(m[7]);
    const __m256 m20 = _mm256_set1_ps(m[8]),  m21 = _mm256_set1_ps(m[9]),  m22 = _mm256_set1_ps(m[10]), m23 = _mm256_set1_ps(m[11]);

    for (; i + 8 <= count; i += 8) {
        const __m256 px = _mm256_loadu_ps(ix + i);
        const __m256 py = _mm256_loadu_ps(iy + i);
        const __m256 pz = _mm256_loadu_ps(iz + i);

        const __m256 rx = _mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(m00, px), _mm256_mul_ps(m01, py)), _mm256_add_ps(_mm256_mul_ps(m02, pz), m03));
        const __m256 ry = _mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(m10, px), _mm256_mul_ps(m11, py)), _mm256_add_ps(_mm256_mul_ps(m12, pz), m13));
        const __m256 rz = _mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(m20, px), _mm256_mul_ps(m21, py)), _mm256_add_ps(_mm256_mul_ps(m22, pz), m23));

        _mm256_storeu_ps(ox + i, rx);
        _mm256_storeu_ps(oy + i, ry);
        _mm256_storeu_ps(oz + i, rz);
    }
#elif defined(__SSE2__)
    const __m128 m00 = _mm_set1_ps(m[0]),  m01 = _mm_set1_ps(m[1]),  m02 = _mm_set1_ps(m[2]),  m03 = _mm_set1_ps(m[3]);
    const __m128 m10 = _mm_set1_ps(m[4]),  m11 = _mm_set1_ps(m[5]),  m12 = _mm_set1_ps(m[6]),  m13 = _mm_set1_ps(m[7]);
    const __m128 m20 = _mm_set1_ps(m[8]),  m21 = _mm_set1_ps(m[9]),  m22 = _mm_set1_ps(m[10]), m23 = _mm_set1_ps(m[11]);

    for (; i + 4 <= count; i += 4) {
        const __m128 px = _mm_loadu_ps(ix + i);
        const __m128 py = _mm_loadu_ps(iy + i);
        const __m128 pz = _mm_loadu_ps(iz + i);

        const __m128 rx = _mm_add_ps(_mm_add_ps(_mm_mul_ps(m00, px), _mm_mul_ps(m01, py)), _mm_add_ps(_mm_mul_ps(m02, pz), m03));
        const __m128 ry = _mm_add_ps(_mm_add_ps(_mm_mul_ps(m10, px), _mm_mul_ps(m11, py)), _mm_add_ps(_mm_mul_ps(m12, pz), m13));
        const __m128 rz = _mm_add_ps(_mm_add_ps(_mm_mul_ps(m20, px), _mm_mul_ps(m21, py)), _mm_add_ps(_mm_mul_ps(m22, pz), m23));

        _mm_storeu_ps(ox + i, rx);
        _mm_storeu_ps(oy + i, ry);
        _mm_storeu_ps(oz + i, rz);
    }
#elif defined(__ARM_NEON)
    const float32x4_t m00 = vdupq_n_f32(m[0]),  m01 = vdupq_n_f32(m[1]),  m02 = vdupq_n_f32(m[2]),  m03 = vdupq_n_f32(m[3]);
    const float32x4_t m10 = vdupq_n_f32(m[4]),  m11 = vdupq_n_f32(m[5]),  m12 = vdupq_n_f32(m[6]),  m13 = vdupq_n_f32(m[7]);
    const float32x4_t m20 = vdupq_n_f32(m[8]),  m21 = vdupq_n_f32(m[9]),  m22 = vdupq_n_f32(m[10]), m23 = vdupq_n_f32(m[11]);

    for (; i + 4 <= count; i += 4) {
        const float32x4_t px = vld1q_f32(ix + i);
        const float32x4_t py = vld1q_f32(iy + i);
        const float32x4_t pz = vld1q_f32(iz + i);

        const float32x4_t rx = vaddq_f32(vaddq_f32(vmulq_f32(m00, px), vmulq_f32(m01, py)), vaddq_f32(vmulq_f32(m02, pz), m03));
        const float32x4_t ry = vaddq_f32(vaddq_f32(vmulq_f32(m10, px), vmulq_f32(m11, py)), vaddq_f32(vmulq_f32(m12, pz), m13));
        const float32x4_t rz = vaddq_f32(vaddq_f32(vmulq_f32(m20, px), vmulq_f32(m21, py)), vaddq_f32(vmulq_f32(m22, pz), m23));

        vst1q_f32(ox + i, rx);
        vst1q_f32(oy + i, ry);
        vst1q_f32(oz + i, rz);
    }
#endif

    for (; i < count; ++i) {
        const float px = ix[i];
        const float py = iy[i];
        const float pz = iz[i];
        ox[i] = m[0] * px + m[1] * py + m[2] * pz + m[3];
        oy[i] = m[4] * px + m[5] * py + m[6] * pz + m[7];
        oz[i] = m[8] * px + m[9] * py + m[10] * pz + m[11];
    }
}

inline const char* simd_backend_name() noexcept {
#if defined(__AVX2__)
    return "AVX2 (8 lanes)";
#elif defined(__SSE2__)
    return "SSE2 (4 lanes)";
#elif defined(__ARM_NEON)
    return "ARM NEON (4 lanes)";
#else
    return "Scalar fallback";
#endif
}

}  // namespace cpp_lessons::simd_math
