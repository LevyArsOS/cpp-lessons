#include "JobSystem/include/job_system.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <vector>

using namespace cpp_lessons::job_system;

namespace {

std::vector<RigidBody> make_bodies(size_t count) {
    std::vector<RigidBody> out(count);
    for (size_t i = 0; i < count; ++i) {
        out[i] = RigidBody{
            static_cast<float>(i % 100),
            static_cast<float>(i % 50),
            static_cast<float>(i % 25),
            static_cast<float>((i % 9) + 1),
            static_cast<float>((i % 7) - 3),
            0.5f,
            0.995f,
            static_cast<uint32_t>(i % 10 != 0 ? 1 : 0)
        };
    }
    return out;
}

void verify_equal(const std::vector<RigidBody>& a, const std::vector<RigidBody>& b) {
    assert(a.size() == b.size());
    for (size_t i = 0; i < a.size(); ++i) {
        assert(std::abs(a[i].x - b[i].x) < 1e-6f);
        assert(std::abs(a[i].y - b[i].y) < 1e-6f);
        assert(std::abs(a[i].z - b[i].z) < 1e-6f);
        assert(std::abs(a[i].vx - b[i].vx) < 1e-6f);
    }
}

void test_200k_parity_across_all_updaters() {
    constexpr size_t kCount = 200'000;
    constexpr float kDt = 0.016f;

    auto single = make_bodies(kCount);
    auto interleaved = single;
    auto chunked = single;
    auto mutexed = make_bodies(20'000);
    auto mutexed_ref = mutexed;

    update_single_thread(single, kDt);
    update_interleaved_stride(interleaved, kDt, 4);

    ChunkedJobSystem jobs(4);
    jobs.parallel_for(chunked.size(), 2048, [&](size_t begin, size_t end) {
        for (size_t i = begin; i < end; ++i) {
            step_body(chunked[i], kDt);
        }
    });

    verify_equal(single, interleaved);
    verify_equal(single, chunked);

    update_single_thread(mutexed_ref, kDt);
    update_fine_mutex(mutexed, kDt, 4);
    verify_equal(mutexed_ref, mutexed);
}

void test_edge_cases_and_chunk_sizes() {
    ChunkedJobSystem jobs(4);
    constexpr float kDt = 0.016f;

    // Empty input.
    std::vector<RigidBody> empty;
    jobs.parallel_for(empty.size(), 64, [&](size_t, size_t) {
        assert(false && "Should not execute on empty range");
    });

    // Prime count (1009) with varying chunk sizes (1, 64, 2048, 10000).
    for (size_t chunk_size : {size_t{1}, size_t{64}, size_t{2048}, size_t{10000}}) {
        auto ref = make_bodies(1009);
        auto got = ref;
        update_single_thread(ref, kDt);
        jobs.parallel_for(got.size(), chunk_size, [&](size_t begin, size_t end) {
            for (size_t i = begin; i < end; ++i) {
                step_body(got[i], kDt);
            }
        });
        verify_equal(ref, got);
    }
}

}  // namespace

int main() {
    test_200k_parity_across_all_updaters();
    test_edge_cases_and_chunk_sizes();
    std::cout << "All JobSystem tests passed.\n";
    return 0;
}
