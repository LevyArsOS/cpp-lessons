#include "MoveSemantics/include/move_semantics.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <utility>
#include <vector>

using namespace cpp_lessons::move_semantics;

namespace {

void test_pointer_identity_and_zero_copy_move() {
    MovableChunk::reset_counters();
    MovableChunk original = make_chunk<MovableChunk>(1024, 3.0f);
    const Waypoint* original_ptr = original.data();
    const float first_x = original.data()[0].x;
    const float last_x = original.data()[1023].x;

    MovableChunk moved(std::move(original));
    assert(moved.data() == original_ptr);
    assert(moved.size() == 1024);
    assert(original.data() == nullptr);
    assert(original.size() == 0);
    assert(std::abs(moved.data()[0].x - first_x) < 1e-6f);
    assert(std::abs(moved.data()[1023].x - last_x) < 1e-6f);
    assert(MovableChunk::copy_count() == 0);
    assert(MovableChunk::move_count() == 1);
}

void test_vector_reallocation_uses_noexcept_move() {
    CopyOnlyChunk::reset_counters();
    MovableChunk::reset_counters();

    constexpr size_t kChunks = 64;
    std::vector<CopyOnlyChunk> copy_vec;
    std::vector<MovableChunk> move_vec;

    // Deliberately omit reserve() to trigger capacity growth reallocations.
    for (size_t i = 0; i < kChunks; ++i) {
        copy_vec.push_back(make_chunk<CopyOnlyChunk>(1024, static_cast<float>(i)));
        move_vec.push_back(make_chunk<MovableChunk>(1024, static_cast<float>(i)));
    }

    assert(copy_vec.size() == kChunks);
    assert(move_vec.size() == kChunks);
    assert(CopyOnlyChunk::copy_count() > kChunks);
    assert(MovableChunk::copy_count() == 0);
    assert(MovableChunk::move_count() > kChunks);

    for (size_t i = 0; i < kChunks; ++i) {
        assert(std::abs(copy_vec[i].data()[10].x - move_vec[i].data()[10].x) < 1e-6f);
    }
}

void test_edge_cases_and_self_move() {
    MovableChunk::reset_counters();
    MovableChunk a = make_chunk<MovableChunk>(128, 7.0f);
    const Waypoint* ptr_a = a.data();

    // Self-move assignment must leave object intact.
    MovableChunk* alias = &a;
    a = std::move(*alias);
    assert(a.data() == ptr_a);
    assert(a.size() == 128);

    // Moving from an empty chunk and destroying moved-from objects.
    MovableChunk empty_src;
    MovableChunk empty_dst(std::move(empty_src));
    assert(empty_dst.data() == nullptr);
    assert(empty_dst.size() == 0);
    assert(empty_src.data() == nullptr);
}

}  // namespace

int main() {
    test_pointer_identity_and_zero_copy_move();
    test_vector_reallocation_uses_noexcept_move();
    test_edge_cases_and_self_move();
    std::cout << "All MoveSemantics tests passed.\n";
    return 0;
}
