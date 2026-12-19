#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <span>
#include <thread>
#include <vector>

namespace cpp_lessons::job_system {

struct RigidBody {
    float x{};
    float y{};
    float z{};
    float vx{};
    float vy{};
    float vz{};
    float drag{0.995f};
    uint32_t active{1};
};

inline void step_body(RigidBody& b, float dt) noexcept {
    if (b.active == 0) return;
    b.vx *= b.drag;
    b.vy *= b.drag;
    b.vz *= b.drag;
    b.x += b.vx * dt;
    b.y += b.vy * dt;
    b.z += b.vz * dt;
}

/// Baseline: sequential single-threaded update.
inline void update_single_thread(std::span<RigidBody> bodies, float dt) {
    for (RigidBody& b : bodies) {
        step_body(b, dt);
    }
}

/// Naive parallel: workers contend on a shared std::mutex per small index batch / item.
inline void update_fine_mutex(std::span<RigidBody> bodies, float dt, size_t num_threads) {
    if (bodies.empty()) return;
    const size_t workers = std::max<size_t>(1, num_threads);
    std::mutex mtx;
    size_t cursor = 0;

    std::vector<std::thread> threads;
    threads.reserve(workers);
    for (size_t t = 0; t < workers; ++t) {
        threads.emplace_back([&]() {
            while (true) {
                size_t idx = 0;
                {
                    std::lock_guard<std::mutex> lock(mtx);
                    if (cursor >= bodies.size()) return;
                    idx = cursor++;
                }
                step_body(bodies[idx], dt);
            }
        });
    }
    for (auto& th : threads) th.join();
}

/// Interleaved stride: thread t updates i = t, t + workers, ... sharing 64-byte cache lines.
inline void update_interleaved_stride(std::span<RigidBody> bodies, float dt, size_t num_threads) {
    if (bodies.empty()) return;
    const size_t workers = std::max<size_t>(1, num_threads);
    std::vector<std::thread> threads;
    threads.reserve(workers);
    for (size_t t = 0; t < workers; ++t) {
        threads.emplace_back([&, t]() {
            for (size_t i = t; i < bodies.size(); i += workers) step_body(bodies[i], dt);
        });
    }
    for (auto& th : threads) th.join();
}

/// Optimized: persistent thread pool dispatching contiguous chunks via lock-free atomic counter.
class ChunkedJobSystem {
public:
    explicit ChunkedJobSystem(size_t num_threads = std::thread::hardware_concurrency())
        : num_workers_(std::max<size_t>(1, num_threads)) {
        workers_.reserve(num_workers_);
        for (size_t i = 0; i < num_workers_; ++i) {
            workers_.emplace_back([this]() { worker_loop(); });
        }
    }

    ~ChunkedJobSystem() {
        {
            std::lock_guard<std::mutex> lock(wake_mtx_);
            stop_ = true;
            ++generation_;
        }
        wake_cv_.notify_all();
        for (auto& w : workers_) {
            w.join();
        }
    }

    ChunkedJobSystem(const ChunkedJobSystem&) = delete;
    ChunkedJobSystem& operator=(const ChunkedJobSystem&) = delete;

    [[nodiscard]] size_t worker_count() const noexcept { return num_workers_; }

    template <typename Fn>
    void parallel_for(size_t count, size_t chunk_size, Fn&& fn) {
        if (count == 0) return;
        const size_t eff_chunk = std::max<size_t>(1, chunk_size);
        const size_t num_chunks = (count + eff_chunk - 1) / eff_chunk;

        auto job = [&](size_t begin, size_t end) { fn(begin, end); };
        std::function<void(size_t, size_t)> erased(job);

        {
            std::lock_guard<std::mutex> lock(wake_mtx_);
            current_fn_ = &erased;
            total_count_ = count;
            chunk_size_ = eff_chunk;
            num_chunks_ = num_chunks;
            next_chunk_.store(0, std::memory_order_relaxed);
            active_workers_.store(num_workers_, std::memory_order_relaxed);
            ++generation_;
        }
        wake_cv_.notify_all();

        std::unique_lock<std::mutex> done_lock(done_mtx_);
        done_cv_.wait(done_lock, [this]() {
            return active_workers_.load(std::memory_order_acquire) == 0;
        });
    }

private:
    void worker_loop() {
        uint64_t seen_gen = 0;
        while (true) {
            std::unique_lock<std::mutex> lock(wake_mtx_);
            wake_cv_.wait(lock, [this, seen_gen]() {
                return stop_ || generation_ != seen_gen;
            });
            if (stop_) {
                return;
            }
            seen_gen = generation_;
            auto* fn = current_fn_;
            const size_t count = total_count_;
            const size_t csize = chunk_size_;
            const size_t nchunks = num_chunks_;
            lock.unlock();

            while (true) {
                const size_t chunk_idx = next_chunk_.fetch_add(1, std::memory_order_relaxed);
                if (chunk_idx >= nchunks) {
                    break;
                }
                const size_t begin = chunk_idx * csize;
                const size_t end = std::min(begin + csize, count);
                (*fn)(begin, end);
            }

            if (active_workers_.fetch_sub(1, std::memory_order_release) == 1) {
                std::lock_guard<std::mutex> dlock(done_mtx_);
                done_cv_.notify_one();
            }
        }
    }

    size_t num_workers_;
    std::vector<std::thread> workers_;
    std::mutex wake_mtx_;
    std::condition_variable wake_cv_;
    std::mutex done_mtx_;
    std::condition_variable done_cv_;
    uint64_t generation_{0};
    bool stop_{false};

    std::function<void(size_t, size_t)>* current_fn_{nullptr};
    size_t total_count_{0};
    size_t chunk_size_{1};
    size_t num_chunks_{0};
    std::atomic<size_t> next_chunk_{0};
    std::atomic<size_t> active_workers_{0};
};

}  // namespace cpp_lessons::job_system
