#include "ZeroCopySerialization/include/zero_copy_serialization.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

using namespace cpp_lessons::zero_copy;

namespace {

bool approx_eq(float a, float b) {
    return std::abs(a - b) < 1e-4f;
}

void verify_record_eq(const WireEntitySnapshot& a, const WireEntitySnapshot& b) {
    assert(a.entity_id == b.entity_id);
    assert(approx_eq(a.x, b.x));
    assert(approx_eq(a.y, b.y));
    assert(approx_eq(a.z, b.z));
    assert(approx_eq(a.vx, b.vx));
    assert(approx_eq(a.vy, b.vy));
    assert(approx_eq(a.vz, b.vz));
    assert(a.health == b.health);
    assert(a.state_flags == b.state_flags);
}

void test_round_trip_parity() {
    constexpr size_t kCount = 20'000;
    std::vector<WireEntitySnapshot> input(kCount);
    for (size_t i = 0; i < kCount; ++i) {
        input[i] = WireEntitySnapshot{
            static_cast<uint32_t>(i + 1),
            static_cast<float>(i) * 0.5f,
            static_cast<float>(i % 100) * 1.25f,
            static_cast<float>(i % 50) * 0.75f,
            1.5f, -0.5f, 0.25f,
            static_cast<uint16_t>(100 + (i % 500)),
            static_cast<uint16_t>(i & 0x0Fu)
        };
    }

    // 1. StreamSerializer
    const std::string text = StreamSerializer::serialize(input);
    std::vector<WireEntitySnapshot> stream_out;
    assert(StreamSerializer::deserialize(text, stream_out));
    assert(stream_out.size() == kCount);

    // 2. SpanBinarySerializer into aligned pre-allocated buffer
    alignas(WireEntitySnapshot) std::vector<std::byte> wire(SpanBinarySerializer::required_bytes(kCount));
    const size_t written = SpanBinarySerializer::serialize(input, wire);
    assert(written == wire.size());

    std::vector<WireEntitySnapshot> span_out(kCount);
    size_t decoded_count = 0;
    assert(SpanBinarySerializer::deserialize(wire, span_out, decoded_count));
    assert(decoded_count == kCount);

    // 3. ZeroCopyPacketView
    std::span<const WireEntitySnapshot> view_out;
    assert(ZeroCopyPacketView::view(wire, view_out));
    assert(view_out.size() == kCount);

    for (size_t i = 0; i < kCount; ++i) {
        verify_record_eq(input[i], stream_out[i]);
        verify_record_eq(input[i], span_out[i]);
        verify_record_eq(input[i], view_out[i]);
    }
}

void test_fault_injection_and_bounds_checks() {
    std::vector<WireEntitySnapshot> single = {
        WireEntitySnapshot{7u, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 100u, 3u}
    };
    alignas(WireEntitySnapshot) std::vector<std::byte> wire(SpanBinarySerializer::required_bytes(1));
    assert(SpanBinarySerializer::serialize(single, wire) == wire.size());

    // Undersized output buffer during serialize.
    std::vector<std::byte> tiny_out(sizeof(PacketHeader));
    assert(SpanBinarySerializer::serialize(single, tiny_out) == 0);

    // Truncated header and truncated payload.
    std::vector<WireEntitySnapshot> out(1);
    size_t out_count = 0;
    std::span<const WireEntitySnapshot> view;
    assert(!SpanBinarySerializer::deserialize(std::span<const std::byte>(wire).subspan(0, 8), out, out_count));
    assert(!SpanBinarySerializer::deserialize(std::span<const std::byte>(wire).subspan(0, wire.size() - 4), out, out_count));
    assert(!ZeroCopyPacketView::view(std::span<const std::byte>(wire).subspan(0, wire.size() - 4), view));

    // Invalid magic number.
    auto bad_magic = wire;
    bad_magic[0] = std::byte{0x00};
    assert(!SpanBinarySerializer::deserialize(bad_magic, out, out_count));
    assert(!ZeroCopyPacketView::view(bad_magic, view));

    // Unaligned payload offset rejected cleanly by ZeroCopyPacketView, while SpanBinarySerializer still succeeds.
    std::vector<std::byte> unaligned_storage(wire.size() + 4);
    std::span<std::byte> unaligned_slice(unaligned_storage.data() + 1, wire.size());
    assert(SpanBinarySerializer::serialize(single, unaligned_slice) == wire.size());
    assert(!ZeroCopyPacketView::view(unaligned_slice, view));
    assert(SpanBinarySerializer::deserialize(unaligned_slice, out, out_count));
    assert(out_count == 1);
    verify_record_eq(single[0], out[0]);
}

}  // namespace

int main() {
    test_round_trip_parity();
    test_fault_injection_and_bounds_checks();
    std::cout << "All ZeroCopySerialization tests passed.\n";
    return 0;
}
