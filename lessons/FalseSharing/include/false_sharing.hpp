#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

namespace cpp_lessons::false_sharing {

struct alignas(64) AlignedSlot {
    uint64_t value{0};
};

static_assert(sizeof(AlignedSlot) == 64, "AlignedSlot must fill a 64-byte cache line");

/// Naive: adjacent uint64_t counters share a single 64-byte cache line (MESI ping-pong).
inline uint64_t run_packed_counters(size_t num_threads, uint64_t iters_per_thread) {
    const size_t workers = std::max<size_t>(1, num_threads);
    std::vector<uint64_t> counters(workers, 0);
    std::vector<std::thread> threads;
    threads.reserve(workers);

    for (size_t t = 0; t < workers; ++t) {
        threads.emplace_back([&, t]() {
            volatile uint64_t* slot = &counters[t];
            for (uint64_t i = 0; i < iters_per_thread; ++i) {
                *slot = *slot + 1;
            }
        });
    }
    for (auto& th : threads) th.join();

    uint64_t total = 0;
    for (uint64_t v : counters) total += v;
    return total;
}

/// Padded: each thread writes to its own 64-byte cache line via alignas(64).
inline uint64_t run_aligned_counters(size_t num_threads, uint64_t iters_per_thread) {
    const size_t workers = std::max<size_t>(1, num_threads);
    std::vector<AlignedSlot> counters(workers);
    std::vector<std::thread> threads;
    threads.reserve(workers);

    for (size_t t = 0; t < workers; ++t) {
        threads.emplace_back([&, t]() {
            volatile uint64_t* slot = &counters[t].value;
            for (uint64_t i = 0; i < iters_per_thread; ++i) {
                *slot = *slot + 1;
            }
        });
    }
    for (auto& th : threads) th.join();

    uint64_t total = 0;
    for (const auto& s : counters) total += s.value;
    return total;
}

/// Best: accumulate in a thread-local register and store once at completion.
inline uint64_t run_local_accumulators(size_t num_threads, uint64_t iters_per_thread) {
    const size_t workers = std::max<size_t>(1, num_threads);
    std::vector<AlignedSlot> counters(workers);
    std::vector<std::thread> threads;
    threads.reserve(workers);

    for (size_t t = 0; t < workers; ++t) {
        threads.emplace_back([&, t]() {
            volatile uint64_t local = 0;
            for (uint64_t i = 0; i < iters_per_thread; ++i) {
                local = local + 1;
            }
            counters[t].value = local;
        });
    }
    for (auto& th : threads) th.join();

    uint64_t total = 0;
    for (const auto& s : counters) total += s.value;
    return total;
}

}  // namespace cpp_lessons::false_sharing
