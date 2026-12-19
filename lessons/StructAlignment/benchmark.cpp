#include "StructAlignment/include/struct_alignment.hpp"

#include <chrono>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <vector>

using namespace cpp_lessons::struct_alignment;

namespace {

constexpr size_t kEntityCount = 100'000;
constexpr int kFrames = 500;

template <typename Entity>
std::pair<double, double> bench(std::vector<Entity>& entities) {
    // Warmup
    volatile double w = update_entities(entities, 2);
    (void)w;

    const auto t0 = std::chrono::steady_clock::now();
    const double checksum = update_entities(entities, kFrames);
    const auto t1 = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    return {ms, checksum};
}

}  // namespace

int main() {
    std::vector<PaddedEntity> padded(kEntityCount);
    std::vector<CompactEntity> compact(kEntityCount);
    std::vector<HotEntity> hot(kEntityCount);

    for (size_t i = 0; i < kEntityCount; ++i) {
        const bool active = (i % 4 != 0);
        const double x = static_cast<double>(i % 256);
        const double y = static_cast<double>(i % 128);
        const int32_t hp = static_cast<int32_t>(100 + (i % 100));
        const int16_t flags = static_cast<int16_t>(i & 7);

        padded[i] = PaddedEntity{active, x, 1, y, hp, false, i, flags, 'E', {}};
        compact[i] = CompactEntity{x, y, i, hp, flags, 1, 'E', active, false, {}};
        hot[i] = HotEntity{x, y, hp, active, false, flags};
    }

    const auto [pad_ms, pad_sum] = bench(padded);
    const auto [cmp_ms, cmp_sum] = bench(compact);
    const auto [hot_ms, hot_sum] = bench(hot);

    std::cout << "StructAlignment Benchmark (" << kEntityCount << " entities x " << kFrames << " frames)\n\n";
    std::cout << std::left << std::setw(24) << "Layout"
              << std::right << std::setw(10) << "sizeof(B)"
              << std::setw(12) << "MB (100k)"
              << std::setw(12) << "Time (ms)"
              << std::setw(10) << "Speedup"
              << std::setw(14) << "Checksum\n";
    std::cout << std::string(82, '-') << "\n";

    auto row = [&](const char* name, size_t sz, double ms, double sum) {
        const double mb = static_cast<double>(sz * kEntityCount) / (1024.0 * 1024.0);
        std::cout << std::left << std::setw(24) << name
                  << std::right << std::setw(10) << sz
                  << std::fixed << std::setprecision(2) << std::setw(12) << mb
                  << std::setprecision(3) << std::setw(12) << ms
                  << std::setprecision(2) << std::setw(9) << (pad_ms / ms) << "x"
                  << std::setprecision(1) << std::setw(14) << sum << "\n";
    };

    row("PaddedEntity", sizeof(PaddedEntity), pad_ms, pad_sum);
    row("CompactEntity", sizeof(CompactEntity), cmp_ms, cmp_sum);
    row("HotEntity (hot/cold)", sizeof(HotEntity), hot_ms, hot_sum);
    return 0;
}
