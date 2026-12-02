# Zero-Copy Binary Serialization with `std::span` in C++20

## Table of Contents

- [Introduction](#introduction)
- [What Actually Happens Under the Hood?](#what-actually-happens-under-the-hood)
- [Step-by-Step Code Walkthrough](#step-by-step-code-walkthrough)
  - [1. `StreamSerializer` (`std::stringstream` Baseline)](#1-streamserializer-stdstringstream-baseline)
  - [2. `SpanBinarySerializer` (Bounds-Checked `std::memcpy`)](#2-spanbinaryserializer-bounds-checked-stdmemcpy)
  - [3. `ZeroCopyPacketView` (Aligned `std::span` View)](#3-zerocopypacketview-aligned-stdspan-view)
- [Benchmark Results](#benchmark-results)
- [Common Pitfalls & When NOT to Use This](#common-pitfalls--when-not-to-use-this)
- [How to Diagnose Serialization Bottlenecks](#how-to-diagnose-serialization-bottlenecks)
- [Summary Comparison](#summary-comparison)

---

## Introduction

Networked game servers and replay systems serialize thousands of entity snapshots every tick. Reaching for `std::ostringstream` / `std::istringstream` is easy to debug, but text streams pay for locale mutexes, virtual `streambuf` dispatch, decimal ASCII conversion, and repeated heap growth.

When a record is **trivially copyable** and has a fixed layout (`WireEntitySnapshot`, 32 bytes), writing and reading raw bytes over a pre-allocated `std::span<std::byte>`—or inspecting aligned buffers in-place with `ZeroCopyPacketView`—eliminates all heap allocations and runs **over 3,600x faster**.

---

## What Actually Happens Under the Hood?

1. **Packet Framing:** The wire buffer starts with a 16-byte `PacketHeader` (`magic`, `version`, `reserved`, `count`, `payload_bytes`) followed immediately by `count * 32` bytes of packed `WireEntitySnapshot` structs.
2. **UB-Safe Copy vs. Aligned View:** `std::memcpy` into a `std::span<WireEntitySnapshot>` works on **any** buffer alignment without violating C++ strict aliasing rules. `ZeroCopyPacketView` goes one step further: it checks `reinterpret_cast<uintptr_t>(payload_ptr) % alignof(WireEntitySnapshot) == 0` and exposes `std::span<const WireEntitySnapshot>` directly in-place.

```mermaid
flowchart LR
    subgraph Buffer["Pre-allocated Wire Buffer (std::span<std::byte>)"]
        H["PacketHeader (16 B): magic | ver | count | bytes"] --> P0["WireEntitySnapshot[0] (32 B)"]
        P0 --> P1["WireEntitySnapshot[1] (32 B)"]
        P1 --> PN["..."]
    end

    Buffer -->|"Unaligned OK: std::memcpy"| S["SpanBinarySerializer"]
    Buffer -->|"Aligned check: 0-copy"| V["ZeroCopyPacketView"]
```

---

## Step-by-Step Code Walkthrough

### 1. `StreamSerializer` (`std::stringstream` Baseline)

In [zero_copy_serialization.hpp](../include/zero_copy_serialization.hpp), `StreamSerializer` formats every `float` and `uint32_t` to ASCII text and parses them back (`5,042.477 ms` for 100 frames equivalent).

### 2. `SpanBinarySerializer` (Bounds-Checked `std::memcpy`)

Before writing or reading, `SpanBinarySerializer` verifies `out_buffer.size() >= total_bytes`, checks `header.magic == kPacketMagic`, and validates `header.payload_bytes == header.count * sizeof(WireEntitySnapshot)`:

```cpp
std::memcpy(out_buffer.data(), &header, sizeof(PacketHeader));
if (payload_bytes > 0) {
    std::memcpy(out_buffer.data() + sizeof(PacketHeader), records.data(), payload_bytes);
}
```

### 3. `ZeroCopyPacketView` (Aligned `std::span` View)

`ZeroCopyPacketView::view` validates the header, byte length, and `alignof(WireEntitySnapshot)` before constructing a read-only `std::span<const WireEntitySnapshot>`, rejecting truncated, corrupted, or misaligned buffers safely.

---

## Benchmark Results

Measured with `./build/ZeroCopySerialization_benchmark` (`g++ 13.3.0 -std=c++20 -O2`) for 20,000 entities x 100 frames equivalent:

| Serializer | Time (ms) | Speedup | Checksum |
|---|---:|---:|---:|
| `std::stringstream` (scaled) | 5,042.477 | 1.0x | 19900.0 |
| `SpanBinarySerializer` (`std::memcpy`) | 3.312 | 1,522.5x | 19900.0 |
| `ZeroCopyPacketView` (`std::span`) | **1.382** | **3,649.4x** | 19900.0 |

---

## Common Pitfalls & When NOT to Use This

- **NEVER serialize non-trivially-copyable types (`std::string`, `std::vector`, pointers):** Always enforce `static_assert(std::is_trivially_copyable_v<T>)`.
- **Beware of endianness across heterogeneous hardware:** Raw `memcpy` assumes matching endianness (little-endian x86/ARM64). Swap byte order when targeting big-endian platforms.
- **Avoid unaligned pointer casts:** Casting `std::byte*` directly to `T*` without checking `alignof(T)` is Undefined Behavior (caught by UBSan). Use `std::memcpy` when alignment is not guaranteed.

---

## How to Diagnose Serialization Bottlenecks

1. **Run with UBSan (`-fsanitize=undefined`):** Immediately catches misaligned pointer dereferences in zero-copy views.
2. **Profile with `perf`:** Look for `std::num_put` / `std::num_get` / `std::locale` symbols indicating text stream bottlenecks.

---

## Summary Comparison

| Criterion | `std::stringstream` | `SpanBinarySerializer` (`memcpy`) | `ZeroCopyPacketView` (`span`) |
|---|---|---|---|
| Heap allocations | Repeated string growth | **0** (caller buffer) | **0** (in-place view) |
| Alignment requirement | None | **None** (`memcpy` is UB-safe) | `alignof(T)` verified |
| 20k x 100 frames time | 5,042.477 ms | 3.312 ms (**1,522.5x**) | **1.382 ms (3,649.4x)** |
| Human readable | Yes | Binary | Binary |
