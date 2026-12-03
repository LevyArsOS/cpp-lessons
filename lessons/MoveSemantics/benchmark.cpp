#include "MoveSemantics/include/move_semantics.hpp"

#include <chrono>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <utility>
#include <vector>

using namespace cpp_lessons::move_semantics;

namespace {

constexpr size_t kChunkCount = 1'000;
constexpr size_t kWaypointsPerChunk = 1'024;

template <typename Chunk>
double run_pipeline(double& out_checksum) {
    std::vector<Chunk> source;
    source.reserve(kChunkCount);
    for (size_t i = 0; i < kChunkCount; ++i) {
        source.push_back(make_chunk<Chunk>(kWaypointsPerChunk, static_cast<float>(i % 64)));
    }

    const auto t0 = std::chrono::steady_clock::now();
    std::vector<Chunk> stage_a;
    for (size_t i = 0; i < kChunkCount; ++i) {
        if constexpr (std::is_same_v<Chunk, MovableChunk>) {
            stage_a.push_back(std::move(source[i]));
        } else {
            stage_a.push_back(source[i]);
        }
    }

    double sum = 0.0;
    for (const auto& c : stage_a) {
        const auto s = c.span();
        sum += static_cast<double>(s[0].x + s.back().x);
    }
    const auto t1 = std::chrono::steady_clock::now();
    out_checksum = sum;
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}

}  // namespace

int main() {
    CopyOnlyChunk::reset_counters();
    double copy_sum = 0.0;
    const double copy_ms = run_pipeline<CopyOnlyChunk>(copy_sum);
    const size_t copy_ops = CopyOnlyChunk::copy_count();

    MovableChunk::reset_counters();
    double move_sum = 0.0;
    const double move_ms = run_pipeline<MovableChunk>(move_sum);
    const size_t move_copies = MovableChunk::copy_count();
    const size_t move_ops = MovableChunk::move_count();

    std::cout << "MoveSemantics Benchmark (" << kChunkCount << " chunks x "
              << kWaypointsPerChunk << " waypoints, vector growth)\n\n";
    std::cout << std::left << std::setw(26) << "Strategy"
              << std::right << std::setw(12) << "Time (ms)"
              << std::setw(10) << "Speedup"
              << std::setw(10) << "Copies"
              << std::setw(10) << "Moves"
              << std::setw(14) << "Checksum\n";
    std::cout << std::string(82, '-') << "\n";

    std::cout << std::left << std::setw(26) << "CopyOnlyChunk (deep copy)"
              << std::right << std::fixed << std::setprecision(3)
              << std::setw(12) << copy_ms
              << std::setw(9) << std::setprecision(2) << 1.00 << "x"
              << std::setw(10) << copy_ops
              << std::setw(10) << 0
              << std::setw(14) << std::setprecision(1) << copy_sum << "\n";

    std::cout << std::left << std::setw(26) << "MovableChunk (noexcept)"
              << std::right << std::fixed << std::setprecision(3)
              << std::setw(12) << move_ms
              << std::setw(9) << std::setprecision(2) << (copy_ms / move_ms) << "x"
              << std::setw(10) << move_copies
              << std::setw(10) << move_ops
              << std::setw(14) << std::setprecision(1) << move_sum << "\n";

    return 0;
}
