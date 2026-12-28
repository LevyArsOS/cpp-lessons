#include "IntrusiveList/include/intrusive_list.hpp"

#include <cassert>
#include <iostream>
#include <random>
#include <vector>

using namespace cpp_lessons::intrusive_list;

int main() {
    {
        constexpr uint32_t kN = 2000;
        VectorOrderQueue vec_q(kN);
        StdListQueue list_q(kN);
        IntrusiveArenaList arena_q(kN);
        std::vector<uint32_t> handles(kN, kNullIndex);

        for (uint32_t i = 0; i < kN; ++i) {
            vec_q.push_back(i);
            list_q.push_back(i);
            handles[i] = arena_q.push_back(i);
            assert(handles[i] != kNullIndex);
        }

        std::mt19937 rng(42);
        for (uint32_t step = 0; step < 500; ++step) {
            const uint32_t id = rng() % kN;
            if (handles[id] != kNullIndex) {
                assert(vec_q.erase_value(id));
                assert(list_q.erase_value(id));
                assert(arena_q.erase(handles[id]));
                handles[id] = kNullIndex;
            }
        }

        for (uint32_t step = 0; step < 300; ++step) {
            const uint32_t id = rng() % kN;
            if (handles[id] != kNullIndex) {
                assert(vec_q.touch_front(id));
                assert(list_q.touch_front(id));
                assert(arena_q.touch_front(handles[id]));
            }
        }

        // Re-insert into recycled free-list slots
        for (uint32_t id = 0; id < kN; ++id) {
            if (handles[id] == kNullIndex) {
                vec_q.push_back(id);
                list_q.push_back(id);
                handles[id] = arena_q.push_back(id);
                assert(handles[id] != kNullIndex);
            }
        }

        std::vector<uint32_t> list_out, arena_out;
        list_q.copy_to(list_out);
        arena_q.copy_to(arena_out);
        assert(vec_q.items() == list_out);
        assert(vec_q.items() == arena_out);
        assert(arena_q.size() == kN);
    }

    {
        IntrusiveArenaList empty(0);
        assert(empty.push_back(1) == kNullIndex);
        assert(!empty.erase(0));
        assert(!empty.touch_front(0));
    }

    std::cout << "All IntrusiveList tests passed successfully.\n";
    return 0;
}
