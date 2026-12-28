#include "SimdMath/include/simd_math.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <vector>

using namespace cpp_lessons::simd_math;

int main() {
    constexpr size_t kCount = 100000;
    constexpr int kIters = 100;
    const Mat4 mat = Mat4::sample_affine();

    std::vector<Vec3> aos_in(kCount), aos_out(kCount);
    SoaPoints soa_in(kCount), soa_scalar_out(kCount), soa_simd_out(kCount);

    for (size_t i = 0; i < kCount; ++i) {
        const float x = static_cast<float>(i % 101) * 0.25f - 10.0f;
        const float y = static_cast<float>(i % 53) * 0.5f - 5.0f;
        const float z = static_cast<float>(i % 37) * 0.1f;
        aos_in[i] = {x, y, z};
        soa_in.x[i] = x;
        soa_in.y[i] = y;
        soa_in.z[i] = z;
    }

    auto measure = [&](auto&& fn) {
        const auto t0 = std::chrono::steady_clock::now();
        for (int it = 0; it < kIters; ++it) fn();
        const auto t1 = std::chrono::steady_clock::now();
        return std::chrono::duration<double, std::milli>(t1 - t0).count();
    };

    const double aos_ms = measure([&]() { transform_points_aos_scalar(aos_in.data(), aos_out.data(), kCount, mat); });
    const double soa_ms = measure([&]() { transform_points_soa_aligned_scalar(soa_in, soa_scalar_out, mat); });
    const double simd_ms = measure([&]() { transform_points_soa_simd(soa_in, soa_simd_out, mat); });

    std::cout << "SimdMath Benchmark (" << kCount << " points x " << kIters << " iters, " << simd_backend_name() << ")\n";
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "AoS Scalar : " << aos_ms << " ms | checksum=" << aos_out.back().x << "\n";
    std::cout << "SoA Scalar : " << soa_ms << " ms | speedup=" << (aos_ms / soa_ms) << "x\n";
    std::cout << "SoA SIMD   : " << simd_ms << " ms | speedup=" << (aos_ms / simd_ms) << "x\n";
    return 0;
}
