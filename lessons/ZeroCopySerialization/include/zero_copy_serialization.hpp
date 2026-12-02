#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace cpp_lessons::zero_copy {

inline constexpr uint32_t kPacketMagic = 0x5A435059u;  // "ZCPY"
inline constexpr uint16_t kPacketVersion = 1u;

struct WireEntitySnapshot {
    uint32_t entity_id{};
    float x{};
    float y{};
    float z{};
    float vx{};
    float vy{};
    float vz{};
    uint16_t health{};
    uint16_t state_flags{};
};

static_assert(sizeof(WireEntitySnapshot) == 32, "WireEntitySnapshot must remain 32 bytes");
static_assert(std::is_trivially_copyable_v<WireEntitySnapshot>, "Snapshot must be trivially copyable");
static_assert(std::has_unique_object_representations_v<WireEntitySnapshot> ||
              sizeof(WireEntitySnapshot) == 32);

struct PacketHeader {
    uint32_t magic{};
    uint16_t version{};
    uint16_t reserved{};
    uint32_t count{};
    uint32_t payload_bytes{};
};

static_assert(sizeof(PacketHeader) == 16, "PacketHeader must remain 16 bytes");
static_assert(std::is_trivially_copyable_v<PacketHeader>, "PacketHeader must be trivially copyable");

/// Naive: formats and parses snapshots via std::ostringstream / std::istringstream.
class StreamSerializer {
public:
    static std::string serialize(std::span<const WireEntitySnapshot> records) {
        std::ostringstream oss;
        oss << records.size() << '\n';
        for (const auto& r : records) {
            oss << r.entity_id << ' ' << r.x << ' ' << r.y << ' ' << r.z << ' '
                << r.vx << ' ' << r.vy << ' ' << r.vz << ' '
                << r.health << ' ' << r.state_flags << '\n';
        }
        return oss.str();
    }

    static bool deserialize(const std::string& text, std::vector<WireEntitySnapshot>& out) {
        std::istringstream iss(text);
        size_t count = 0;
        if (!(iss >> count)) {
            return false;
        }
        out.clear();
        out.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            WireEntitySnapshot r{};
            if (!(iss >> r.entity_id >> r.x >> r.y >> r.z >> r.vx >> r.vy >> r.vz
                      >> r.health >> r.state_flags)) {
                return false;
            }
            out.push_back(r);
        }
        return true;
    }
};

/// Optimized: bounds-checked binary std::memcpy serializer over a pre-allocated std::span<std::byte>.
class SpanBinarySerializer {
public:
    [[nodiscard]] static size_t required_bytes(size_t count) noexcept {
        return sizeof(PacketHeader) + (count * sizeof(WireEntitySnapshot));
    }

    [[nodiscard]] static size_t serialize(
        std::span<const WireEntitySnapshot> records,
        std::span<std::byte> out_buffer) noexcept {
        const size_t payload_bytes = records.size() * sizeof(WireEntitySnapshot);
        const size_t total_bytes = sizeof(PacketHeader) + payload_bytes;
        if (out_buffer.size() < total_bytes) {
            return 0;
        }

        const PacketHeader header{
            kPacketMagic,
            kPacketVersion,
            0u,
            static_cast<uint32_t>(records.size()),
            static_cast<uint32_t>(payload_bytes)
        };
        std::memcpy(out_buffer.data(), &header, sizeof(PacketHeader));
        if (payload_bytes > 0) {
            std::memcpy(out_buffer.data() + sizeof(PacketHeader), records.data(), payload_bytes);
        }
        return total_bytes;
    }

    [[nodiscard]] static bool deserialize(
        std::span<const std::byte> buffer,
        std::span<WireEntitySnapshot> out_records,
        size_t& out_count) noexcept {
        out_count = 0;
        if (buffer.size() < sizeof(PacketHeader)) {
            return false;
        }

        PacketHeader header{};
        std::memcpy(&header, buffer.data(), sizeof(PacketHeader));
        if (header.magic != kPacketMagic || header.version != kPacketVersion) {
            return false;
        }

        const size_t expected_payload = static_cast<size_t>(header.count) * sizeof(WireEntitySnapshot);
        if (header.payload_bytes != expected_payload ||
            buffer.size() < sizeof(PacketHeader) + expected_payload ||
            out_records.size() < header.count) {
            return false;
        }

        if (expected_payload > 0) {
            std::memcpy(out_records.data(), buffer.data() + sizeof(PacketHeader), expected_payload);
        }
        out_count = header.count;
        return true;
    }
};

/// Zero-copy view: validates header, size, and alignment, returning a direct span without copying payload bytes.
class ZeroCopyPacketView {
public:
    [[nodiscard]] static bool view(
        std::span<const std::byte> buffer,
        std::span<const WireEntitySnapshot>& out_view) noexcept {
        out_view = {};
        if (buffer.size() < sizeof(PacketHeader)) {
            return false;
        }

        PacketHeader header{};
        std::memcpy(&header, buffer.data(), sizeof(PacketHeader));
        if (header.magic != kPacketMagic || header.version != kPacketVersion) {
            return false;
        }

        const size_t expected_payload = static_cast<size_t>(header.count) * sizeof(WireEntitySnapshot);
        if (header.payload_bytes != expected_payload ||
            buffer.size() < sizeof(PacketHeader) + expected_payload) {
            return false;
        }

        const std::byte* payload_ptr = buffer.data() + sizeof(PacketHeader);
        if (reinterpret_cast<uintptr_t>(payload_ptr) % alignof(WireEntitySnapshot) != 0) {
            return false;
        }

        out_view = std::span<const WireEntitySnapshot>(
            reinterpret_cast<const WireEntitySnapshot*>(payload_ptr),
            header.count);
        return true;
    }
};

}  // namespace cpp_lessons::zero_copy
