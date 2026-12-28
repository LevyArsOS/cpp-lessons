#include "SimdMath/include/simd_math.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using namespace cpp_lessons::simd_math;

static void check_parity(size_t count) {
    const Mat4 mat = Mat4::sample_affine();
    std::vector<Vec3> aos_in(count), aos_out(count);
    SoaPoints soa_in(count), soa_scalar_out(count), soa_simd_out(count);

    for (size_t i = 0; i < count; ++i) {
        const float x = static_cast<float>(i % 101) * 0.25f - 10.0f;
        const float y = static_cast<float>(i % 53) * 0.5f - 5.0f;
        const float z = static_cast<float>(i % 37) * 0.1f;
        aos_in[i] = {x, y, z};
        soa_in.x[i] = x;
        soa_in.y[i] = y;
        soa_in.z[i] = z;
    }

    transform_points_aos_scalar(aos_in.data(), aos_out.data(), count, mat);
    transform_points_soa_aligned_scalar(soa_in, soa_scalar_out, mat);
    transform_points_soa_simd(soa_in, soa_simd_out, mat);

    for (size_t i = 0; i < count; ++i) {
        assert(std::fabs(aos_out[i].x - soa_scalar_out.x[i]) < 1e-5f);
        assert(std::fabs(aos_out[i].y - soa_scalar_out.y[i]) < 1e-5f);
        assert(std::fabs(aos_out[i].z - soa_scalar_out.z[i]) < 1e-5f);
        assert(std::fabs(aos_out[i].x - soa_simd_out.x[i]) < 1e-5f);
        assert(std::fabs(aos_out[i].y - soa_simd_out.y[i]) < 1e-5f);
        assert(std::fabs(aos_out[i].z - soa_simd_out.z[i]) < 1e-5f);
    }
}

int main() {
    check_parity(0);
    check_parity(1);
    check_parity(7);
    check_parity(100000);
    check_parity(100003);
    std::cout << "All SimdMath tests passed successfully (" << simd_backend_name() << ").\n";
    return 0;
}
