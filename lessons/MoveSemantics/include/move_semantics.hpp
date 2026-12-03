#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace cpp_lessons::move_semantics {

struct Waypoint {
    float x{};
    float y{};
    float z{};
    float cost{};
};

static_assert(sizeof(Waypoint) == 16);

/// Baseline: Rule-of-3 buffer owner with no move constructor/assignment.
/// Every transfer or std::vector reallocation allocates a new 16 KB buffer and copies all elements.
class CopyOnlyChunk {
public:
    explicit CopyOnlyChunk(size_t count = 0)
        : size_(count), data_(count > 0 ? new Waypoint[count]{} : nullptr) {}

    ~CopyOnlyChunk() { delete[] data_; }

    CopyOnlyChunk(const CopyOnlyChunk& other)
        : size_(other.size_), data_(other.size_ > 0 ? new Waypoint[other.size_] : nullptr) {
        if (size_ > 0) {
            std::copy_n(other.data_, size_, data_);
        }
        ++copy_count_;
    }

    CopyOnlyChunk& operator=(const CopyOnlyChunk& other) {
        if (this == &other) {
            return *this;
        }
        Waypoint* next = other.size_ > 0 ? new Waypoint[other.size_] : nullptr;
        if (other.size_ > 0) {
            std::copy_n(other.data_, other.size_, next);
        }
        delete[] data_;
        data_ = next;
        size_ = other.size_;
        ++copy_count_;
        return *this;
    }

    [[nodiscard]] size_t size() const noexcept { return size_; }
    [[nodiscard]] Waypoint* data() noexcept { return data_; }
    [[nodiscard]] const Waypoint* data() const noexcept { return data_; }
    [[nodiscard]] std::span<const Waypoint> span() const noexcept { return {data_, size_}; }

    static void reset_counters() noexcept { copy_count_ = 0; }
    [[nodiscard]] static size_t copy_count() noexcept { return copy_count_; }

private:
    size_t size_{0};
    Waypoint* data_{nullptr};
    inline static size_t copy_count_{0};
};

/// Optimized: Rule-of-5 buffer owner with noexcept move constructor and move assignment.
/// Transfers ownership in O(1) by stealing the raw pointer without heap allocation.
class MovableChunk {
public:
    explicit MovableChunk(size_t count = 0)
        : size_(count), data_(count > 0 ? new Waypoint[count]{} : nullptr) {}

    ~MovableChunk() { delete[] data_; }

    MovableChunk(const MovableChunk& other)
        : size_(other.size_), data_(other.size_ > 0 ? new Waypoint[other.size_] : nullptr) {
        if (size_ > 0) {
            std::copy_n(other.data_, size_, data_);
        }
        ++copy_count_;
    }

    MovableChunk& operator=(const MovableChunk& other) {
        if (this == &other) {
            return *this;
        }
        Waypoint* next = other.size_ > 0 ? new Waypoint[other.size_] : nullptr;
        if (other.size_ > 0) {
            std::copy_n(other.data_, other.size_, next);
        }
        delete[] data_;
        data_ = next;
        size_ = other.size_;
        ++copy_count_;
        return *this;
    }

    MovableChunk(MovableChunk&& other) noexcept
        : size_(std::exchange(other.size_, 0)),
          data_(std::exchange(other.data_, nullptr)) {
        ++move_count_;
    }

    MovableChunk& operator=(MovableChunk&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        delete[] data_;
        size_ = std::exchange(other.size_, 0);
        data_ = std::exchange(other.data_, nullptr);
        ++move_count_;
        return *this;
    }

    [[nodiscard]] size_t size() const noexcept { return size_; }
    [[nodiscard]] Waypoint* data() noexcept { return data_; }
    [[nodiscard]] const Waypoint* data() const noexcept { return data_; }
    [[nodiscard]] std::span<const Waypoint> span() const noexcept { return {data_, size_}; }

    static void reset_counters() noexcept {
        copy_count_ = 0;
        move_count_ = 0;
    }
    [[nodiscard]] static size_t copy_count() noexcept { return copy_count_; }
    [[nodiscard]] static size_t move_count() noexcept { return move_count_; }

private:
    size_t size_{0};
    Waypoint* data_{nullptr};
    inline static size_t copy_count_{0};
    inline static size_t move_count_{0};
};

static_assert(std::is_nothrow_move_constructible_v<MovableChunk>,
              "MovableChunk must be noexcept move-constructible for std::vector");
static_assert(std::is_nothrow_move_assignable_v<MovableChunk>,
              "MovableChunk must be noexcept move-assignable");

template <typename Chunk>
Chunk make_chunk(size_t waypoints, float seed) {
    Chunk chunk(waypoints);
    for (size_t i = 0; i < waypoints; ++i) {
        chunk.data()[i] = Waypoint{
            seed + static_cast<float>(i),
            seed * 0.5f,
            static_cast<float>(i & 15u),
            1.25f
        };
    }
    return chunk;  // NRVO: constructed directly in caller slot
}

}  // namespace cpp_lessons::move_semantics
