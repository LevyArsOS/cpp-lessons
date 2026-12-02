# ZeroCopySerialization Benchmark

## Environment
- Compiler: `g++ 13.3.0` (`-std=c++20 -O2`), CMake Release build (`./build/ZeroCopySerialization_benchmark`)
- Workload: 20,000 `WireEntitySnapshot` records (32 bytes each) serialized and decoded across 100 frames equivalent

## Results

| Serializer | Time (ms) | Speedup | Checksum |
|---|---:|---:|---:|
| `std::stringstream` (scaled) | 5,042.477 | 1.0x | 19900.0 |
| `SpanBinarySerializer` (`std::memcpy`) | 3.312 | 1,522.5x | 19900.0 |
| `ZeroCopyPacketView` (`std::span`) | **1.382** | **3,649.4x** | 19900.0 |

## Key Takeaways
- `std::stringstream` spends over 5 seconds on locale locking, virtual `streambuf` calls, base-10 float formatting/parsing, and dynamic string reallocations.
- `SpanBinarySerializer` copies raw `WireEntitySnapshot` bytes directly into a pre-allocated `std::span<std::byte>` via `std::memcpy` in **3.312 ms** (**1,522.5x** faster, `0` heap allocations).
- `ZeroCopyPacketView` verifies header magic/version/alignment and returns a `std::span<const WireEntitySnapshot>` directly over the wire buffer in **1.382 ms** (**3,649.4x** faster) without copying payload bytes on decode.
