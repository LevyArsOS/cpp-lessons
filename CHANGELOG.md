# Changelog

All notable changes to this project are documented here. Format: [Keep a Changelog](https://keepachangelog.com), versioning: [SemVer](https://semver.org).

## [0.4.0](https://github.com/LevyArsOS/cpp-lessons/compare/v0.3.0...v0.4.0) - 2026-12-19

### Added
- **spatial-grid:** add Circle2D, VectorCellGrid, and FlatSpatialGrid [#15] (029ec75)
- **job-system:** add RigidBody and ChunkedJobSystem header [#11] (b5289e3)
- **struct-alignment:** add PaddedEntity, CompactEntity, and HotEntity [#10] (3b711d7)
- **move-semantics:** add CopyOnlyChunk and noexcept MovableChunk [#9] (2451b65)

### Documentation
- **readme:** update learning path diagram for v0.4.0 [#55] (1cab346)
- **vector-vs-list:** note swap-and-pop index invalidation and C# parallel [#53] (ea3cd7b)
- **spatial-grid:** add Portuguese tutorial [#15] (94c9f1f)
- **job-system:** add Portuguese tutorial [#11] (a502f47)
- **struct-alignment:** add byte-offset table to tutorials [#10] (95a13f2)
- **move-semantics:** add Portuguese tutorial and update index [#9] (2d3e895)

## [0.3.0](https://github.com/LevyArsOS/cpp-lessons/compare/v0.2.0...v0.3.0) - 2026-12-02

### Added
- **zero-copy-serialization:** add Stream, SpanBinary, and ZeroCopyPacketView [#12] (262ed0c)
- **custom-allocator:** add std::pmr frame scratch builders [#8] (530c5da)
- **sparse-set:** add dense ECS SparseSet<T> container [#7] (4be155a)

### Performance
- **zero-copy-serialization:** add 20k-entity serialization benchmark [#12] (c0484a2)
- **sparse-set:** add 100k-entity benchmark runner [#7] (1edd0c9)

### Documentation
- **zero-copy-serialization:** add Portuguese tutorial and update index [#12] (cb82205)
- **custom-allocator:** add Portuguese tutorial and update index [#8] (47853d6)
- **tutorials:** upgrade Mermaid diagrams and clarify systems jargon [#42] (d17d1b4)
- **sparse-set:** add Portuguese tutorial and update index [#7] (735bed4)

## [0.2.0](https://github.com/LevyArsOS/cpp-lessons/compare/v0.1.0...v0.2.0) - 2026-11-15

### Added
- **common:** add bench_utils.hpp and unit tests [#28] (ecd8e1a)
- **string-view-sso:** add Naive, StringView, and Interned catalogs [#6] (ec8746e)

### Fixed
- **cmake:** keep assertions enabled for test targets in Release builds [#36] (7dc6bcf)

### Documentation
- **readme:** organize learning paths and expand glossary [#27] (d02b028)
- **string-view-sso:** add benchmark results, bilingual tutorials, and glossary [#6] (c22f1ce)

## [0.1.0] - 2026-11-14

### Added
- **static-dispatch:** add fn table, tag switch, and CRTP dispatch models [#5] (d1e41b9)
- **soa-vs-aos:** add AosParticles, SoaParticles and unit tests [#4] (0ee9e53)
- **contiguous-objects:** add PointerParticleSystem, ContiguousParticleSystem and tests [#3] (7d2c133)
- **vector-vs-list:** add ListWorld, DequeWorld, VectorSwapPopWorld and unit tests [#2] (5b6775b)
- **memory-pool:** add benchmark runner and performance report [#1] (5c3eb18)

### Performance
- **static-dispatch:** add benchmark harness and results [#5] (60d8b54)

### Documentation
- **static-dispatch:** add bilingual tutorials, README, and glossary [#5] (cae5e6a)
- **soa-vs-aos:** add benchmark, results, tutorials, README and glossary entries [#4] (904fbc8)
- **contiguous-objects:** add benchmark, results, tutorials, README and glossary entries [#3] (fb90091)
- **vector-vs-list:** add benchmark, results, tutorials, README and glossary entries [#2] (fbb9283)
- **memory-pool:** update topics table and glossary [#1] (a53f953)

