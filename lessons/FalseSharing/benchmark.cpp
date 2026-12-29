#include "FalseSharing/include/false_sharing.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>

using namespace cpp_lessons::false_sharing;

int main() {
    constexpr size_t kThreads = 8;
    constexpr uint64_t kIters = 10000000;

    auto measure = [&](auto&& fn) {
        const auto t0 = std::chrono::steady_clock::now();
        const uint64_t total = fn();
        const auto t1 = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        return std::pair{ms, total};
    };

    const auto [packed_ms, packed_sum] = measure([&]() { return run_packed_counters(kThreads, kIters); });
    const auto [aligned_ms, aligned_sum] = measure([&]() { return run_aligned_counters(kThreads, kIters); });
    const auto [local_ms, local_sum] = measure([&]() { return run_local_accumulators(kThreads, kIters); });

    std::cout << "FalseSharing Benchmark (" << kThreads << " threads x " << kIters << " iters)\n";
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "PackedCounters     : " << packed_ms << " ms | sum=" << packed_sum << "\n";
    std::cout << "AlignedCounters    : " << aligned_ms << " ms | sum=" << aligned_sum
              << " | speedup=" << (packed_ms / aligned_ms) << "x\n";
    std::cout << "LocalAccumulators  : " << local_ms << " ms | sum=" << local_sum
              << " | speedup=" << (packed_ms / local_ms) << "x\n";
    return 0;
}
