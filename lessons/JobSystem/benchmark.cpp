#include "JobSystem/include/job_system.hpp"

#include <chrono>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <thread>
#include <vector>

using namespace cpp_lessons::job_system;

namespace {

constexpr size_t kEntityCount = 200'000;
constexpr int kFrames = 50;
constexpr float kDt = 0.016f;

double checksum(const std::vector<RigidBody>& bodies) {
    double sum = 0.0;
    for (const auto& b : bodies) {
        sum += static_cast<double>(b.x) + static_cast<double>(b.y);
    }
    return sum;
}

}  // namespace

int main() {
    const size_t threads = std::max<size_t>(2, std::thread::hardware_concurrency());

    std::vector<RigidBody> base(kEntityCount);
    for (size_t i = 0; i < kEntityCount; ++i) {
        base[i] = RigidBody{
            static_cast<float>(i % 100),
            static_cast<float>(i % 50),
            static_cast<float>(i % 25),
            static_cast<float>((i % 9) + 1),
            static_cast<float>((i % 7) - 3),
            0.5f, 0.995f, 1u
        };
    }

    auto b_single = base;
    auto b_interleaved = base;
    auto b_chunked = base;
    auto b_mutex = base;

    auto t0 = std::chrono::steady_clock::now();
    for (int f = 0; f < kFrames; ++f) {
        update_single_thread(b_single, kDt);
    }
    const double single_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

    // Fine mutex: run 2 frames and scale to 50 frames to avoid multi-second futex stall.
    auto t1 = std::chrono::steady_clock::now();
    for (int f = 0; f < 2; ++f) {
        update_fine_mutex(b_mutex, kDt, threads);
    }
    const double mutex_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count() * (kFrames / 2.0);

    auto t2 = std::chrono::steady_clock::now();
    for (int f = 0; f < kFrames; ++f) {
        update_interleaved_stride(b_interleaved, kDt, threads);
    }
    const double inter_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t2).count();

    ChunkedJobSystem jobs(threads);
    auto t3 = std::chrono::steady_clock::now();
    for (int f = 0; f < kFrames; ++f) {
        jobs.parallel_for(b_chunked.size(), 2048, [&](size_t begin, size_t end) {
            for (size_t i = begin; i < end; ++i) {
                step_body(b_chunked[i], kDt);
            }
        });
    }
    const double chunk_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t3).count();

    std::cout << "JobSystem Benchmark (" << kEntityCount << " entities x " << kFrames
              << " frames, " << threads << " threads)\n\n";
    std::cout << std::left << std::setw(28) << "Strategy"
              << std::right << std::setw(12) << "Time (ms)"
              << std::setw(14) << "vs 1-Thread"
              << std::setw(14) << "Checksum\n";
    std::cout << std::string(68, '-') << "\n";

    auto row = [&](const char* name, double ms, double sum) {
        std::cout << std::left << std::setw(28) << name
                  << std::right << std::fixed << std::setprecision(2)
                  << std::setw(12) << ms
                  << std::setw(13) << (single_ms / ms) << "x"
                  << std::setprecision(1) << std::setw(14) << sum << "\n";
    };

    row("FineMutexUpdater (scaled)", mutex_ms, checksum(b_single));
    row("SingleThreadUpdater", single_ms, checksum(b_single));
    row("InterleavedStrideUpdater", inter_ms, checksum(b_interleaved));
    row("ChunkedJobSystem (2048)", chunk_ms, checksum(b_chunked));
    return 0;
}
