#include "SpatialGrid/include/spatial_grid.hpp"

#include <cassert>
#include <iostream>
#include <random>
#include <vector>

using namespace cpp_lessons::spatial_grid;

int main() {
    {
        constexpr size_t kCount = 10000;
        constexpr float kWorld = 1500.0f;
        constexpr float kCell = 20.0f;
        constexpr int kDim = 75;

        std::mt19937 rng(42);
        std::uniform_real_distribution<float> pos_dist(0.0f, kWorld);
        std::uniform_real_distribution<float> rad_dist(3.0f, 8.0f);

        std::vector<Circle2D> bodies(kCount);
        for (auto& b : bodies) {
            b.x = pos_dist(rng);
            b.y = pos_dist(rng);
            b.radius = rad_dist(rng);
        }

        const auto brute = find_collisions_brute_force(bodies);
        VectorCellGrid vec_grid(kDim, kDim, kCell);
        FlatSpatialGrid flat_grid(kDim, kDim, kCell, kCount);

        const auto vec_res = vec_grid.query_pairs(bodies);
        const auto flat_res = flat_grid.query_pairs(bodies);

        assert(brute == vec_res);
        assert(brute == flat_res);
        assert(brute.count > 0);
    }

    {
        std::vector<Circle2D> edge_bodies = {
            {19.5f, 10.0f, 3.0f},
            {21.0f, 10.0f, 3.0f},
            {-5.0f, -5.0f, 2.0f},
            {-4.0f, -5.0f, 2.0f},
            {150.0f, 150.0f, 1.0f},
        };
        const auto brute = find_collisions_brute_force(edge_bodies);
        VectorCellGrid vec_grid(5, 5, 20.0f);
        FlatSpatialGrid flat_grid(5, 5, 20.0f, edge_bodies.size());
        assert(brute == vec_grid.query_pairs(edge_bodies));
        assert(brute == flat_grid.query_pairs(edge_bodies));
    }

    {
        std::vector<Circle2D> empty;
        FlatSpatialGrid flat_grid(4, 4, 10.0f, 4);
        assert(find_collisions_brute_force(empty).count == 0);
        assert(flat_grid.query_pairs(empty).count == 0);
    }

    std::cout << "All SpatialGrid tests passed successfully.\n";
    return 0;
}
