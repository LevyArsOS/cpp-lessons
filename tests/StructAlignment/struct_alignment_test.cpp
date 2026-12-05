#include "StructAlignment/include/struct_alignment.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>

using namespace cpp_lessons::struct_alignment;

namespace {

void test_layout_sizes_and_offsets() {
    static_assert(alignof(PaddedEntity) == 8);
    static_assert(alignof(CompactEntity) == 8);
    static_assert(alignof(HotEntity) == 8);

    assert(sizeof(HotEntity) == 24);
    assert(sizeof(CompactEntity) == 104);
    assert(sizeof(PaddedEntity) == 120);

    // PaddedEntity inserts 7 padding bytes after `active` before `double x`.
    assert(offsetof(PaddedEntity, x) == 8);
    // CompactEntity packs x, y, id, health, flags, team, tag, active, dirty with zero gaps.
    assert(offsetof(CompactEntity, x) == 0);
    assert(offsetof(CompactEntity, y) == 8);
    assert(offsetof(CompactEntity, id) == 16);
    assert(offsetof(CompactEntity, health) == 24);
    assert(offsetof(CompactEntity, flags) == 28);
    assert(offsetof(CompactEntity, team) == 30);
    assert(offsetof(CompactEntity, tag) == 31);
    assert(offsetof(CompactEntity, active) == 32);
    assert(offsetof(CompactEntity, dirty) == 33);
}

void test_100k_entity_update_parity_and_boundaries() {
    constexpr size_t kCount = 100'000;
    std::vector<PaddedEntity> padded(kCount);
    std::vector<CompactEntity> compact(kCount);
    std::vector<HotEntity> hot(kCount);
    std::vector<ColdEntity> cold(kCount);

    for (size_t i = 0; i < kCount; ++i) {
        const bool active = (i % 5 != 0);
        const double x = static_cast<double>(i % 1000) - 500.0;
        const double y = static_cast<double>(i % 500) * 0.5;
        const int32_t hp = (i == 0) ? std::numeric_limits<int32_t>::max() : static_cast<int32_t>(100 + (i % 200));
        const int16_t flags = static_cast<int16_t>(i & 0x0F);

        padded[i] = PaddedEntity{active, x, static_cast<uint8_t>(i & 7), y, hp, false, i, flags, 'A', {}};
        compact[i] = CompactEntity{x, y, i, hp, flags, static_cast<uint8_t>(i & 7), 'A', active, false, {}};
        hot[i] = HotEntity{x, y, hp, active, false, flags};
        cold[i] = ColdEntity{i, static_cast<uint8_t>(i & 7), 'A', {}};
    }

    const double sum_padded = update_entities(padded, 5);
    const double sum_compact = update_entities(compact, 5);
    const double sum_hot = update_entities(hot, 5);

    assert(std::abs(sum_padded - sum_compact) < 1e-4);
    assert(std::abs(sum_padded - sum_hot) < 1e-4);
    assert(hot[0].health == std::numeric_limits<int32_t>::max());
    assert(!hot[0].dirty && hot[1].dirty && !hot[5].dirty);
    assert(cold[5].id == 5);
}

}  // namespace

int main() {
    test_layout_sizes_and_offsets();
    test_100k_entity_update_parity_and_boundaries();
    std::cout << "All StructAlignment tests passed.\n";
    return 0;
}
