#include "ZeroCopySerialization/include/zero_copy_serialization.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

using namespace cpp_lessons::zero_copy;

namespace {

constexpr size_t kEntityCount = 20'000;
constexpr int kStreamFrames = 5;
constexpr int kBinaryFrames = 100;

}  // namespace

int main() {
    std::vector<WireEntitySnapshot> input(kEntityCount);
    for (size_t i = 0; i < kEntityCount; ++i) {
        input[i] = WireEntitySnapshot{
            static_cast<uint32_t>(i + 1),
            static_cast<float>(i % 256) * 0.5f,
            static_cast<float>(i % 128) * 0.25f,
            static_cast<float>(i % 64) * 0.125f,
            1.0f, 2.0f, 3.0f,
            static_cast<uint16_t>(100 + (i % 100)),
            static_cast<uint16_t>(i & 7u)
        };
    }

    // 1. StreamSerializer (scaled by 20x from 5 frames to 100 frames equivalent for fair comparison)
    std::vector<WireEntitySnapshot> stream_out;
    double stream_sum = 0.0;
    const auto t0 = std::chrono::steady_clock::now();
    for (int f = 0; f < kStreamFrames; ++f) {
        const std::string text = StreamSerializer::serialize(input);
        (void)StreamSerializer::deserialize(text, stream_out);
        stream_sum += stream_out[0].x + static_cast<double>(stream_out.back().health);
    }
    const auto t1 = std::chrono::steady_clock::now();
    const double stream_ms_100 =
        std::chrono::duration<double, std::milli>(t1 - t0).count() * (static_cast<double>(kBinaryFrames) / kStreamFrames);

    // 2. SpanBinarySerializer (memcpy)
    alignas(WireEntitySnapshot) std::vector<std::byte> wire(SpanBinarySerializer::required_bytes(kEntityCount));
    std::vector<WireEntitySnapshot> span_out(kEntityCount);
    double span_sum = 0.0;
    const auto t2 = std::chrono::steady_clock::now();
    for (int f = 0; f < kBinaryFrames; ++f) {
        (void)SpanBinarySerializer::serialize(input, wire);
        size_t count = 0;
        (void)SpanBinarySerializer::deserialize(wire, span_out, count);
        span_sum += span_out[0].x + static_cast<double>(span_out.back().health);
    }
    const auto t3 = std::chrono::steady_clock::now();
    const double span_ms = std::chrono::duration<double, std::milli>(t3 - t2).count();

    // 3. ZeroCopyPacketView (serialize + zero-copy view)
    double view_sum = 0.0;
    const auto t4 = std::chrono::steady_clock::now();
    for (int f = 0; f < kBinaryFrames; ++f) {
        (void)SpanBinarySerializer::serialize(input, wire);
        std::span<const WireEntitySnapshot> view;
        if (ZeroCopyPacketView::view(wire, view)) {
            view_sum += view[0].x + static_cast<double>(view.back().health);
        }
    }
    const auto t5 = std::chrono::steady_clock::now();
    const double view_ms = std::chrono::duration<double, std::milli>(t5 - t4).count();

    std::cout << "ZeroCopySerialization Benchmark (" << kEntityCount << " entities x "
              << kBinaryFrames << " frames equivalent)\n\n";
    std::cout << std::left << std::setw(30) << "Serializer"
              << std::right << std::setw(14) << "Time (ms)"
              << std::setw(12) << "Speedup"
              << std::setw(14) << "Checksum\n";
    std::cout << std::string(70, '-') << "\n";

    auto row = [&](const char* name, double ms, double sum) {
        std::cout << std::left << std::setw(30) << name
                  << std::right << std::fixed << std::setprecision(3)
                  << std::setw(14) << ms
                  << std::setw(11) << std::setprecision(1) << (stream_ms_100 / ms) << "x"
                  << std::setw(14) << std::setprecision(1) << sum << "\n";
    };

    row("std::stringstream (scaled)", stream_ms_100, stream_sum * (kBinaryFrames / kStreamFrames));
    row("SpanBinarySerializer (memcpy)", span_ms, span_sum);
    row("ZeroCopyPacketView (span)", view_ms, view_sum);
    return 0;
}
