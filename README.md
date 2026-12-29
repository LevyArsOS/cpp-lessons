# C++ Lessons

Practical C++20 lessons for game development with runnable examples, tutorials in English and
Brazilian Portuguese, and benchmarks that measure the cost of each approach.

[![CI](https://github.com/LevyArsOS/cpp-lessons/actions/workflows/ci.yml/badge.svg?branch=develop)](https://github.com/LevyArsOS/cpp-lessons/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/LevyArsOS/cpp-lessons?sort=semver)](https://github.com/LevyArsOS/cpp-lessons/releases)
[![License: MIT](https://img.shields.io/github/license/LevyArsOS/cpp-lessons)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)](https://en.cppreference.com/w/cpp/20)
[![Languages: EN | PT-BR](https://img.shields.io/badge/tutorials-EN%20%7C%20PT--BR-green)](#topics)

## Contents

- [Motivation](#motivation)
- [Topics](#topics)
- [Getting started](#getting-started)
- [Project structure](#project-structure)
- [Contributing](#contributing)
- [License](#license)

## Motivation

This project is motivated by [learning by teaching](https://en.wikipedia.org/wiki/Learning_by_teaching),
in the spirit of the **Feynman technique**: explaining a topic in simple terms to find the gaps in
your own understanding. Each lesson contrasts a naive approach with a cache-friendly, allocation-aware
optimized approach used in game loops, backed by reproducible benchmarks and explanations in both
English and Brazilian Portuguese.

## Topics

Lessons are grouped into progressive hardware optimization learning paths:

```mermaid
flowchart LR
    M["1. Memory &amp; Allocators<br/>(MemoryPool, StringViewSso, CustomAllocator, MoveSemantics)"] --> D["2. Data Layout &amp; Cache<br/>(VectorVsList, ContiguousObjects, SoaVsAos, SparseSet, StructAlignment, SpatialGrid)"]
    D --> C["3. Dispatch &amp; Control Flow<br/>(StaticDispatch)"]
    C --> P["4. Concurrency &amp; Serialization<br/>(ZeroCopySerialization, JobSystem)"]
```

### 1. Memory & Allocators

| Lesson | Tutorial | Benchmark | Focus |
|---|---|---|---|
| Memory Pool | [English](lessons/MemoryPool/Tutorial/en.md) · [Português](lessons/MemoryPool/Tutorial/pt-br.md) | [Results](lessons/MemoryPool/Benchmark.md) | Free-list pools & linear arenas vs `new`/`delete` |
| String View & SSO | [English](lessons/StringViewSso/Tutorial/en.md) · [Português](lessons/StringViewSso/Tutorial/pt-br.md) | [Results](lessons/StringViewSso/Benchmark.md) | Zero-alloc lookups (`is_transparent`) & string interning |
| Custom Allocator (`std::pmr`) | [English](lessons/CustomAllocator/Tutorial/en.md) · [Português](lessons/CustomAllocator/Tutorial/pt-br.md) | [Results](lessons/CustomAllocator/Benchmark.md) | `monotonic_buffer_resource` & `unsynchronized_pool_resource` |
| Move Semantics | [English](lessons/MoveSemantics/Tutorial/en.md) · [Português](lessons/MoveSemantics/Tutorial/pt-br.md) | [Results](lessons/MoveSemantics/Benchmark.md) | `noexcept` Rule-of-5 pointer stealing & NRVO |

### 2. Data Layout & Cache

| Lesson | Tutorial | Benchmark | Focus |
|---|---|---|---|
| Vector vs List | [English](lessons/VectorVsList/Tutorial/en.md) · [Português](lessons/VectorVsList/Tutorial/pt-br.md) | [Results](lessons/VectorVsList/Benchmark.md) | Contiguous traversal & $O(1)$ swap-and-pop removal |
| Contiguous Objects | [English](lessons/ContiguousObjects/Tutorial/en.md) · [Português](lessons/ContiguousObjects/Tutorial/pt-br.md) | [Results](lessons/ContiguousObjects/Benchmark.md) | `std::vector<T>` values vs scattered `unique_ptr<T>` |
| SoA vs AoS | [English](lessons/SoaVsAos/Tutorial/en.md) · [Português](lessons/SoaVsAos/Tutorial/pt-br.md) | [Results](lessons/SoaVsAos/Benchmark.md) | Cache-line density, hot/cold splitting & SIMD |
| Sparse Set | [English](lessons/SparseSet/Tutorial/en.md) · [Português](lessons/SparseSet/Tutorial/pt-br.md) | [Results](lessons/SparseSet/Benchmark.md) | Dense ECS component pools & $O(1)$ swap-and-pop |
| Struct Alignment | [English](lessons/StructAlignment/Tutorial/en.md) · [Português](lessons/StructAlignment/Tutorial/pt-br.md) | [Results](lessons/StructAlignment/Benchmark.md) | Member ordering, padding elimination & hot/cold split |
| Spatial Grid | [English](lessons/SpatialGrid/Tutorial/en.md) · [Português](lessons/SpatialGrid/Tutorial/pt-br.md) | [Results](lessons/SpatialGrid/Benchmark.md) | Prefix-sum flat uniform grid vs `vector<vector<T>>` & brute force |
| Intrusive List | [English](lessons/IntrusiveList/Tutorial/en.md) · [Português](lessons/IntrusiveList/Tutorial/pt-br.md) | [Results](lessons/IntrusiveList/Benchmark.md) | Contiguous arena intrusive list & free-list vs `std::list` / `vector::erase` |
| SIMD Math | [English](lessons/SimdMath/Tutorial/en.md) · [Português](lessons/SimdMath/Tutorial/pt-br.md) | [Results](lessons/SimdMath/Benchmark.md) | Portable AVX2/SSE2/NEON SoA 4x4 affine batch transforms |

### 3. Dispatch & Control Flow

| Lesson | Tutorial | Benchmark | Focus |
|---|---|---|---|
| Static Dispatch | [English](lessons/StaticDispatch/Tutorial/en.md) · [Português](lessons/StaticDispatch/Tutorial/pt-br.md) | [Results](lessons/StaticDispatch/Benchmark.md) | Homogeneous CRTP buckets vs `virtual` vtable dispatch |

### 4. Concurrency & Serialization

| Lesson | Tutorial | Benchmark | Focus |
|---|---|---|---|
| Zero-Copy Serialization | [English](lessons/ZeroCopySerialization/Tutorial/en.md) · [Português](lessons/ZeroCopySerialization/Tutorial/pt-br.md) | [Results](lessons/ZeroCopySerialization/Benchmark.md) | `std::span<std::byte>` binary `memcpy` & aligned packet views |
| Job System | [English](lessons/JobSystem/Tutorial/en.md) · [Português](lessons/JobSystem/Tutorial/pt-br.md) | [Results](lessons/JobSystem/Benchmark.md) | Persistent worker pool & contiguous chunking vs false sharing |
| False Sharing | [English](lessons/FalseSharing/Tutorial/en.md) · [Português](lessons/FalseSharing/Tutorial/pt-br.md) | [Results](lessons/FalseSharing/Benchmark.md) | `alignas(64)` cache-line padding & local accumulators (91x speedup) |


## Getting started

Prerequisite: a C++20 compiler (`g++ >= 13` or `clang++ >= 16`) and CMake `>= 3.24`.

```bash
git clone https://github.com/LevyArsOS/cpp-lessons.git
cd cpp-lessons
scripts/check    # build (warnings as errors) + unit tests
```

## Project structure

Each topic is a lesson under `lessons/<Lesson>/` with practical examples, a tutorial, unit tests,
and benchmarks that compare the approaches.

```text
lessons/<Lesson>/
  include/           naive and optimized header/implementation types
  benchmark.cpp      benchmark runner for the lesson
  Benchmark.md       recorded benchmark results and analysis
  Tutorial/en.md     tutorial in English
  Tutorial/pt-br.md  tutorial in Brazilian Portuguese
tests/<Lesson>/      unit tests for the example types
scripts/check        build and test entry point (also run by CI)
```

## Contributing

Changes land through pull requests to `develop`; see [CONTRIBUTING.md](CONTRIBUTING.md) (including
how to add a lesson) and the shared vocabulary in [GLOSSARY.md](GLOSSARY.md). Report
vulnerabilities privately as described in [SECURITY.md](SECURITY.md).

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## Author

**[LevyArsOS](https://github.com/LevyArsOS)**
