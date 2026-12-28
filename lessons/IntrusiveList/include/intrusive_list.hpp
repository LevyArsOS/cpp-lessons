#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <list>
#include <vector>

namespace cpp_lessons::intrusive_list {

constexpr uint32_t kNullIndex = std::numeric_limits<uint32_t>::max();

class VectorOrderQueue {
public:
    explicit VectorOrderQueue(size_t reserve_cap = 0) { items_.reserve(reserve_cap); }

    void push_back(uint32_t value) { items_.push_back(value); }

    bool erase_value(uint32_t value) {
        const auto it = std::find(items_.begin(), items_.end(), value);
        if (it == items_.end()) return false;
        items_.erase(it);
        return true;
    }

    bool touch_front(uint32_t value) {
        if (!erase_value(value)) return false;
        items_.insert(items_.begin(), value);
        return true;
    }

    [[nodiscard]] size_t size() const noexcept { return items_.size(); }
    [[nodiscard]] const std::vector<uint32_t>& items() const noexcept { return items_; }

private:
    std::vector<uint32_t> items_;
};

class StdListQueue {
public:
    explicit StdListQueue(size_t max_id) : handles_(max_id), present_(max_id, false) {}

    void push_back(uint32_t value) {
        items_.push_back(value);
        auto it = items_.end();
        --it;
        handles_[value] = it;
        present_[value] = true;
    }

    bool erase_value(uint32_t value) {
        if (value >= present_.size() || !present_[value]) return false;
        items_.erase(handles_[value]);
        present_[value] = false;
        return true;
    }

    bool touch_front(uint32_t value) {
        if (value >= present_.size() || !present_[value]) return false;
        items_.splice(items_.begin(), items_, handles_[value]);
        return true;
    }

    [[nodiscard]] size_t size() const noexcept { return items_.size(); }

    void copy_to(std::vector<uint32_t>& out) const {
        out.clear();
        for (uint32_t v : items_) out.push_back(v);
    }

private:
    std::list<uint32_t> items_;
    std::vector<std::list<uint32_t>::iterator> handles_;
    std::vector<bool> present_;
};

class IntrusiveArenaList {
public:
    struct Node {
        uint32_t value{0};
        uint32_t prev{kNullIndex};
        uint32_t next{kNullIndex};
        bool active{false};
    };

    explicit IntrusiveArenaList(size_t capacity) : nodes_(capacity) {
        for (size_t i = 0; i < capacity; ++i) {
            nodes_[i].next = (i + 1 < capacity) ? static_cast<uint32_t>(i + 1) : kNullIndex;
        }
        free_head_ = capacity > 0 ? 0u : kNullIndex;
    }

    uint32_t push_back(uint32_t value) {
        if (free_head_ == kNullIndex) return kNullIndex;
        const uint32_t idx = free_head_;
        free_head_ = nodes_[idx].next;

        Node& n = nodes_[idx];
        n.value = value;
        n.active = true;
        n.prev = tail_;
        n.next = kNullIndex;

        if (tail_ != kNullIndex)
            nodes_[tail_].next = idx;
        else
            head_ = idx;
        tail_ = idx;
        ++size_;
        return idx;
    }

    bool erase(uint32_t idx) {
        if (idx >= nodes_.size() || !nodes_[idx].active) return false;
        unlink(idx);
        nodes_[idx].active = false;
        nodes_[idx].prev = kNullIndex;
        nodes_[idx].next = free_head_;
        free_head_ = idx;
        --size_;
        return true;
    }

    bool touch_front(uint32_t idx) {
        if (idx >= nodes_.size() || !nodes_[idx].active) return false;
        if (head_ == idx) return true;
        unlink(idx);
        nodes_[idx].prev = kNullIndex;
        nodes_[idx].next = head_;
        if (head_ != kNullIndex)
            nodes_[head_].prev = idx;
        else
            tail_ = idx;
        head_ = idx;
        return true;
    }

    [[nodiscard]] size_t size() const noexcept { return size_; }

    void copy_to(std::vector<uint32_t>& out) const {
        out.clear();
        for (uint32_t cur = head_; cur != kNullIndex; cur = nodes_[cur].next) {
            out.push_back(nodes_[cur].value);
        }
    }

private:
    void unlink(uint32_t idx) noexcept {
        Node& n = nodes_[idx];
        if (n.prev != kNullIndex)
            nodes_[n.prev].next = n.next;
        else
            head_ = n.next;
        if (n.next != kNullIndex)
            nodes_[n.next].prev = n.prev;
        else
            tail_ = n.prev;
    }

    std::vector<Node> nodes_;
    uint32_t head_{kNullIndex};
    uint32_t tail_{kNullIndex};
    uint32_t free_head_{kNullIndex};
    size_t size_{0};
};

}  // namespace cpp_lessons::intrusive_list
