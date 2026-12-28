#include "IntrusiveList/include/intrusive_list.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

using namespace cpp_lessons::intrusive_list;

int main() {
    constexpr uint32_t kN = 50000;
    constexpr uint32_t kOps = 50000;

    std::mt19937 rng(123);
    std::vector<uint32_t> order(kOps);
    for (uint32_t i = 0; i < kOps; ++i) order[i] = rng() % kN;

    // 1. IntrusiveArenaList (50k push + 50k erase/reinsert)
    double arena_ms = 0.0;
    uint64_t arena_sum = 0;
    {
        IntrusiveArenaList q(kN);
        std::vector<uint32_t> h(kN, kNullIndex);
        const auto t0 = std::chrono::steady_clock::now();
        for (uint32_t i = 0; i < kN; ++i) h[i] = q.push_back(i);
        for (uint32_t id : order) {
            if (h[id] != kNullIndex) {
                q.erase(h[id]);
                h[id] = q.push_back(id);
            }
        }
        const auto t1 = std::chrono::steady_clock::now();
        arena_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        arena_sum = q.size();
    }

    // 2. StdListQueue (50k push + 50k erase/reinsert)
    double list_ms = 0.0;
    uint64_t list_sum = 0;
    {
        StdListQueue q(kN);
        const auto t0 = std::chrono::steady_clock::now();
        for (uint32_t i = 0; i < kN; ++i) q.push_back(i);
        for (uint32_t id : order) {
            q.erase_value(id);
            q.push_back(id);
        }
        const auto t1 = std::chrono::steady_clock::now();
        list_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        list_sum = q.size();
    }

    // 3. VectorOrderQueue (scaled from 5,000 ops to avoid multi-second run)
    double vec_scaled_ms = 0.0;
    {
        constexpr uint32_t kSample = 5000;
        VectorOrderQueue q(kN);
        for (uint32_t i = 0; i < kN; ++i) q.push_back(i);
        const auto t0 = std::chrono::steady_clock::now();
        for (uint32_t i = 0; i < kSample; ++i) {
            const uint32_t id = order[i];
            q.erase_value(id);
            q.push_back(id);
        }
        const auto t1 = std::chrono::steady_clock::now();
        const double sample_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        vec_scaled_ms = sample_ms * (static_cast<double>(kOps) / kSample);
    }

    std::cout << "IntrusiveList Benchmark (" << kN << " elements, " << kOps << " erase+reinsert ops)\n";
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "VectorOrderQueue (scaled): " << vec_scaled_ms << " ms\n";
    std::cout << "StdListQueue             : " << list_ms << " ms | size=" << list_sum << "\n";
    std::cout << "IntrusiveArenaList       : " << arena_ms << " ms | size=" << arena_sum
              << " | vs std::list=" << (list_ms / arena_ms) << "x"
              << " | vs vector::erase=" << (vec_scaled_ms / arena_ms) << "x\n";
    return 0;
}
