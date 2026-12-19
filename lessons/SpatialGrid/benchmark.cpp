#include "SpatialGrid/include/spatial_grid.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

using namespace cpp_lessons::spatial_grid;

int main() {
    constexpr size_t kCount = 10000;
    constexpr int kFrames = 10;
    constexpr float kWorld = 1500.0f;
    constexpr float kCell = 20.0f;
    constexpr int kDim = 75;

    std::mt19937 rng(42);
    std::uniform_real_distribution<float> pos_dist(0.0f, kWorld);
    std::uniform_real_distribution<float> rad_dist(3.0f, 8.0f);

    std::vector<Circle2D> bodies(kCount);
    for (auto& b : bodies) {
        b.x = pos_dist(rng);
        b.y = pos_dist(rng);
        b.radius = rad_dist(rng);
    }

    VectorCellGrid vec_grid(kDim, kDim, kCell);
    FlatSpatialGrid flat_grid(kDim, kDim, kCell, kCount);

    // Warm up grids once
    (void)vec_grid.query_pairs(bodies);
    (void)flat_grid.query_pairs(bodies);

    auto measure = [&](auto&& fn) {
        const auto t0 = std::chrono::steady_clock::now();
        BroadphaseResult last{};
        for (int f = 0; f < kFrames; ++f) {
            last = fn();
        }
        const auto t1 = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        return std::pair{ms, last};
    };

    const auto [brute_ms, brute_res] = measure([&]() { return find_collisions_brute_force(bodies); });
    const auto [vec_ms, vec_res] = measure([&]() { return vec_grid.query_pairs(bodies); });
    const auto [flat_ms, flat_res] = measure([&]() { return flat_grid.query_pairs(bodies); });

    std::cout << "SpatialGrid Benchmark (" << kCount << " bodies x " << kFrames << " frames)\n";
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "BruteForce     : " << brute_ms << " ms | pairs=" << brute_res.count
              << " | checksum=" << brute_res.checksum << "\n";
    std::cout << "VectorCellGrid : " << vec_ms << " ms | pairs=" << vec_res.count
              << " | speedup=" << (brute_ms / vec_ms) << "x\n";
    std::cout << "FlatSpatialGrid: " << flat_ms << " ms | pairs=" << flat_res.count
              << " | speedup=" << (brute_ms / flat_ms) << "x\n";
    return 0;
}
