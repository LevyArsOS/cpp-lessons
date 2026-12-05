#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cpp_lessons::struct_alignment {

/// Baseline: interleaved 1-byte, 4-byte, and 8-byte members plus embedded 64-byte cold metadata.
struct PaddedEntity {
    bool active{true};
    double x{};
    uint8_t team{};
    double y{};
    int32_t health{};
    bool dirty{false};
    uint64_t id{};
    int16_t flags{};
    char tag{'E'};
    std::array<uint8_t, 64> cold_metadata{};
};

/// Intermediate: exact same fields sorted by descending alignment (0 internal padding on core fields).
struct CompactEntity {
    double x{};
    double y{};
    uint64_t id{};
    int32_t health{};
    int16_t flags{};
    uint8_t team{};
    char tag{'E'};
    bool active{true};
    bool dirty{false};
    std::array<uint8_t, 64> cold_metadata{};
};

/// Optimized: hot per-frame fields only (24 bytes), split from cold metadata.
struct HotEntity {
    double x{};
    double y{};
    int32_t health{};
    bool active{true};
    bool dirty{false};
    int16_t flags{};
};

struct ColdEntity {
    uint64_t id{};
    uint8_t team{};
    char tag{'E'};
    std::array<uint8_t, 64> cold_metadata{};
};

static_assert(sizeof(HotEntity) == 24, "HotEntity should be 24 bytes");
static_assert(sizeof(CompactEntity) == 104, "CompactEntity should be 104 bytes");
static_assert(sizeof(PaddedEntity) == 120, "PaddedEntity should be 120 bytes");
static_assert(sizeof(HotEntity) < sizeof(CompactEntity) && sizeof(CompactEntity) < sizeof(PaddedEntity));

template <typename Entity>
double update_entities(std::vector<Entity>& entities, int frames) {
    double checksum = 0.0;
    for (int f = 0; f < frames; ++f) {
        for (Entity& e : entities) {
            if (e.active) {
                e.x += 0.25 * static_cast<double>((e.flags & 3) + 1);
                e.y -= 0.125 * static_cast<double>((e.health & 7) + 1);
                e.dirty = true;
            }
        }
    }
    for (const Entity& e : entities) {
        checksum += e.x + e.y + static_cast<double>(e.health);
    }
    return checksum;
}

}  // namespace cpp_lessons::struct_alignment
