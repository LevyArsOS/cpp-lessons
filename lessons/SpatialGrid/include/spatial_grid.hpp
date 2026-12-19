#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace cpp_lessons::spatial_grid {

struct Circle2D {
    float x{};
    float y{};
    float radius{};
};

struct BroadphaseResult {
    size_t count{0};
    uint64_t checksum{0};
    bool operator==(const BroadphaseResult&) const noexcept = default;
};

inline BroadphaseResult find_collisions_brute_force(std::span<const Circle2D> bodies) {
    BroadphaseResult res{};
    for (size_t i = 0; i + 1 < bodies.size(); ++i) {
        const float xi = bodies[i].x;
        const float yi = bodies[i].y;
        const float ri = bodies[i].radius;
        for (size_t j = i + 1; j < bodies.size(); ++j) {
            const float dx = bodies[j].x - xi;
            const float dy = bodies[j].y - yi;
            const float rsum = ri + bodies[j].radius;
            if (dx * dx + dy * dy <= rsum * rsum) {
                ++res.count;
                res.checksum += static_cast<uint64_t>(i) * 100003ULL + j;
            }
        }
    }
    return res;
}

class VectorCellGrid {
public:
    VectorCellGrid(int cols, int rows, float cell_size)
        : cols_(std::max(1, cols)),
          rows_(std::max(1, rows)),
          inv_cell_size_(1.0f / std::max(0.001f, cell_size)),
          cells_(static_cast<size_t>(cols_) * static_cast<size_t>(rows_)) {}

    BroadphaseResult query_pairs(std::span<const Circle2D> bodies) {
        for (auto& c : cells_) c.clear();
        for (uint32_t i = 0; i < static_cast<uint32_t>(bodies.size()); ++i) {
            const int cx = clamp_coord(static_cast<int>(std::floor(bodies[i].x * inv_cell_size_)), cols_);
            const int cy = clamp_coord(static_cast<int>(std::floor(bodies[i].y * inv_cell_size_)), rows_);
            cells_[static_cast<size_t>(cy * cols_ + cx)].push_back(i);
        }

        BroadphaseResult res{};
        for (uint32_t i = 0; i < static_cast<uint32_t>(bodies.size()); ++i) {
            const float xi = bodies[i].x;
            const float yi = bodies[i].y;
            const float ri = bodies[i].radius;
            const int cx = clamp_coord(static_cast<int>(std::floor(xi * inv_cell_size_)), cols_);
            const int cy = clamp_coord(static_cast<int>(std::floor(yi * inv_cell_size_)), rows_);
            const int min_x = std::max(0, cx - 1);
            const int max_x = std::min(cols_ - 1, cx + 1);
            const int min_y = std::max(0, cy - 1);
            const int max_y = std::min(rows_ - 1, cy + 1);

            for (int ny = min_y; ny <= max_y; ++ny) {
                for (int nx = min_x; nx <= max_x; ++nx) {
                    const auto& bucket = cells_[static_cast<size_t>(ny * cols_ + nx)];
                    for (uint32_t j : bucket) {
                        if (j <= i) continue;
                        const float dx = bodies[j].x - xi;
                        const float dy = bodies[j].y - yi;
                        const float rsum = ri + bodies[j].radius;
                        if (dx * dx + dy * dy <= rsum * rsum) {
                            ++res.count;
                            res.checksum += static_cast<uint64_t>(i) * 100003ULL + j;
                        }
                    }
                }
            }
        }
        return res;
    }

private:
    static int clamp_coord(int v, int limit) noexcept {
        return v < 0 ? 0 : (v >= limit ? limit - 1 : v);
    }

    int cols_;
    int rows_;
    float inv_cell_size_;
    std::vector<std::vector<uint32_t>> cells_;
};

class FlatSpatialGrid {
public:
    FlatSpatialGrid(int cols, int rows, float cell_size, size_t max_bodies)
        : cols_(std::max(1, cols)),
          rows_(std::max(1, rows)),
          inv_cell_size_(1.0f / std::max(0.001f, cell_size)),
          cell_counts_(static_cast<size_t>(cols_) * static_cast<size_t>(rows_), 0),
          cell_offsets_(static_cast<size_t>(cols_) * static_cast<size_t>(rows_) + 1, 0),
          write_cursors_(static_cast<size_t>(cols_) * static_cast<size_t>(rows_), 0),
          entity_cells_(max_bodies, 0),
          sorted_entities_(max_bodies, 0) {}

    void rebuild(std::span<const Circle2D> bodies) {
        std::fill(cell_counts_.begin(), cell_counts_.end(), 0);
        for (size_t i = 0; i < bodies.size(); ++i) {
            const int cx = clamp_coord(static_cast<int>(std::floor(bodies[i].x * inv_cell_size_)), cols_);
            const int cy = clamp_coord(static_cast<int>(std::floor(bodies[i].y * inv_cell_size_)), rows_);
            const uint32_t cell = static_cast<uint32_t>(cy * cols_ + cx);
            entity_cells_[i] = cell;
            ++cell_counts_[cell];
        }

        uint32_t running = 0;
        for (size_t c = 0; c < cell_counts_.size(); ++c) {
            cell_offsets_[c] = running;
            write_cursors_[c] = running;
            running += cell_counts_[c];
        }
        cell_offsets_[cell_counts_.size()] = running;

        for (uint32_t i = 0; i < static_cast<uint32_t>(bodies.size()); ++i) {
            const uint32_t cell = entity_cells_[i];
            sorted_entities_[write_cursors_[cell]++] = i;
        }
    }

    BroadphaseResult query_pairs(std::span<const Circle2D> bodies) {
        rebuild(bodies);
        BroadphaseResult res{};
        for (uint32_t i = 0; i < static_cast<uint32_t>(bodies.size()); ++i) {
            const float xi = bodies[i].x;
            const float yi = bodies[i].y;
            const float ri = bodies[i].radius;
            const int cx = clamp_coord(static_cast<int>(std::floor(xi * inv_cell_size_)), cols_);
            const int cy = clamp_coord(static_cast<int>(std::floor(yi * inv_cell_size_)), rows_);
            const int min_x = std::max(0, cx - 1);
            const int max_x = std::min(cols_ - 1, cx + 1);
            const int min_y = std::max(0, cy - 1);
            const int max_y = std::min(rows_ - 1, cy + 1);

            for (int ny = min_y; ny <= max_y; ++ny) {
                for (int nx = min_x; nx <= max_x; ++nx) {
                    const size_t cell = static_cast<size_t>(ny * cols_ + nx);
                    const uint32_t begin = cell_offsets_[cell];
                    const uint32_t end = cell_offsets_[cell + 1];
                    for (uint32_t k = begin; k < end; ++k) {
                        const uint32_t j = sorted_entities_[k];
                        if (j <= i) continue;
                        const float dx = bodies[j].x - xi;
                        const float dy = bodies[j].y - yi;
                        const float rsum = ri + bodies[j].radius;
                        if (dx * dx + dy * dy <= rsum * rsum) {
                            ++res.count;
                            res.checksum += static_cast<uint64_t>(i) * 100003ULL + j;
                        }
                    }
                }
            }
        }
        return res;
    }

private:
    static int clamp_coord(int v, int limit) noexcept {
        return v < 0 ? 0 : (v >= limit ? limit - 1 : v);
    }

    int cols_;
    int rows_;
    float inv_cell_size_;
    std::vector<uint32_t> cell_counts_;
    std::vector<uint32_t> cell_offsets_;
    std::vector<uint32_t> write_cursors_;
    std::vector<uint32_t> entity_cells_;
    std::vector<uint32_t> sorted_entities_;
};

}  // namespace cpp_lessons::spatial_grid
