#include "FalseSharing/include/false_sharing.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

using namespace cpp_lessons::false_sharing;

int main() {
    static_assert(sizeof(AlignedSlot) == 64);
    std::vector<AlignedSlot> slots(8);
    for (size_t i = 0; i + 1 < slots.size(); ++i) {
        const auto a = reinterpret_cast<uintptr_t>(&slots[i]);
        const auto b = reinterpret_cast<uintptr_t>(&slots[i + 1]);
        assert(b - a >= 64);
    }

    constexpr uint64_t kIters = 100000;
    for (size_t threads : {size_t{4}, size_t{8}}) {
        const uint64_t expected = threads * kIters;
        assert(run_packed_counters(threads, kIters) == expected);
        assert(run_aligned_counters(threads, kIters) == expected);
        assert(run_local_accumulators(threads, kIters) == expected);
    }

    std::cout << "All FalseSharing tests passed successfully.\n";
    return 0;
}
