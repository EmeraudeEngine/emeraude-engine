---
id: 2026-12-15-i9-14900k-rtti-group-a-skeletal-dispatch
title: RTTI removal group A — the per-cycle skeletal-data lookup of a Visual, dynamic_cast against the virtual accessor
date: 2026-12-15
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "n/a (CPU only); GCC 14.2.0, Google Benchmark 1.9.1"
build: Release
heads:
  emeraude-engine: develop@c23f532a (the code mirrored is fd163e39's Visual::processLogics())
  emeraude-base: develop@ca2665b9
idle: true
supersedes: []
tags: [rtti, dispatch, micro-benchmark, scenes, visual]
---

# RTTI removal group A — the per-cycle skeletal-data lookup of a Visual

## Goal

The item `rtti-removal` asked for a before/after measurement of group A's hot path. Reading the code placed it: in
`Component::Visual::processLogics()`, while a `Visual` has no skeletal animator — every NON-skinned visual, forever —
each logic cycle looked its renderable up for skeletal data. Before `fd163e39`: `weak_ptr::expired()`, then
`dynamic_cast< const SkeletalDataTrait * >(lock().get())` (a cross-cast from `Renderable::Abstract` to a mixin); after:
`lock()` once, then the virtual `Renderable::Abstract::skeletalData()`. The frame time does not see it (logic thread),
the console exposes no logic-cycle duration and `perf` needs a privilege the session does not have: owner decision
(2026-12-15) — a Google Benchmark of that step, as Ave Performus prescribes for pure code.

## Setup

- A scratch project (not in the repository; its three files are below): the hierarchy mirrored in a SHARED library
  built `-O3 -march=x86-64 -fvisibility=hidden` with default-visibility classes, as `libEmeraude.so` is
  (`ResourceTrait` : `enable_shared_from_this`, `NameableTrait`, `FlagTrait`, `ObservableTrait`;
  `Renderable::Abstract` : `ResourceTrait`; `MeshResource final` : `Abstract`, `SkeletalDataTrait` — the cross-cast
  succeeds; `SpriteResource final` : `Abstract` — it fails). The benchmark executable walks 1000 `weak_ptr`s per
  iteration with each form.
- `taskset -c 2 ./bench --benchmark_repetitions=7 --benchmark_report_aggregates_only=true --benchmark_min_time=0.5s`,
  load average 1.10 on 32 threads, nothing else building. Google Benchmark warned that CPU frequency scaling was on.

## Results

Median of 7 repetitions, per iteration of 1000 visuals (CPU time); coefficient of variation in brackets.

| Renderable | Before (`dynamic_cast`) | After (`skeletalData()`) | Per visual | Change |
|---|---|---|---|---|
| `MeshResource` (cast succeeds) | 15 702 ns (2.15 %) | 6 964 ns (0.29 %) | 15.7 → 7.0 ns | −56 % |
| `SpriteResource` (cast fails) | 12 336 ns (0.16 %) | 7 363 ns (0.44 %) | 12.3 → 7.4 ns | −40 % |

## Observations

- The accessor wins well outside the noise in both cases (Ave Performus: ≥ 5 %, median of ≥ 5 runs). What is left
  after (~7 ns) is mostly the `weak_ptr::lock()` atomics, common to both forms.
- At scene scale the gain is small: about 8 µs per logic cycle for 1000 static visuals, under 0.1 % of a 16.7 ms
  cycle. Group A was decided for robustness (no RTTI), not speed; this run proves it costs nothing and gains a little.
- Not measured: macOS, where a `dynamic_cast` across the dylib boundary may compare type names (`docs/caution-points.md`
  § macOS: typeid, std::any and dynamic_cast across the engine boundary) — the "before" cost there was likely higher.
- The per-cycle lookup itself remains for a visual that will never be skinned; caching "this renderable has no
  skeletal data" once loaded would remove it entirely (an observation, not a decision).

## References

- Item `docs/todo/rtti-removal.md` § Verification and flip; commit `fd163e39` (group A).
- Plan: projet-alpha `docs/plans/ave-performus.md` (the A/B rule).

## The scratch project

`hierarchy.hpp`:

```cpp
// Mirrors the engine's Renderable hierarchy for the group A A/B (rtti-removal):
// ResourceTrait : enable_shared_from_this, NameableTrait, FlagTrait, ObservableTrait (polymorphic)
// Renderable::Abstract : ResourceTrait;  MeshResource final : Abstract, SkeletalDataTrait (non-polymorphic mixin)
// SpriteResource final : Abstract (no skeletal data).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#define API __attribute__((visibility("default")))
struct API NameableTrait { explicit NameableTrait (std::string n) : m_name(std::move(n)) {} virtual ~NameableTrait () = default; std::string m_name; };
template< typename T > struct FlagTrait { T m_flags{0}; };
struct API ObservableTrait { virtual ~ObservableTrait () = default; virtual std::size_t classUID () const noexcept = 0; virtual bool is (std::size_t) const noexcept = 0; };
struct API SkeletalDataTrait { bool hasSkeletalData () const noexcept { return m_has; } bool m_has{false}; };
struct API ResourceTrait : std::enable_shared_from_this< ResourceTrait >, NameableTrait, FlagTrait< std::uint32_t >, ObservableTrait {
	explicit ResourceTrait (std::string n) : NameableTrait(std::move(n)) {}
	virtual bool load () noexcept;
};
struct API Abstract : ResourceTrait {
	using ResourceTrait::ResourceTrait;
	virtual const SkeletalDataTrait * skeletalData () const noexcept;   // after group A
	virtual int layerCount () const noexcept;
};
struct API MeshResource final : Abstract, SkeletalDataTrait {
	using Abstract::Abstract;
	std::size_t classUID () const noexcept override;
	bool is (std::size_t) const noexcept override;
	const SkeletalDataTrait * skeletalData () const noexcept override;
};
struct API SpriteResource final : Abstract {
	using Abstract::Abstract;
	std::size_t classUID () const noexcept override;
	bool is (std::size_t) const noexcept override;
};
API std::shared_ptr< const Abstract > makeMesh ();
API std::shared_ptr< const Abstract > makeSprite ();
```

`hierarchy.cpp`:

```cpp
#include "hierarchy.hpp"
bool ResourceTrait::load () noexcept { return true; }
const SkeletalDataTrait * Abstract::skeletalData () const noexcept { return nullptr; }
int Abstract::layerCount () const noexcept { return 1; }
std::size_t MeshResource::classUID () const noexcept { return 1; }
bool MeshResource::is (std::size_t u) const noexcept { return u == 1; }
const SkeletalDataTrait * MeshResource::skeletalData () const noexcept { return this; }
std::size_t SpriteResource::classUID () const noexcept { return 2; }
bool SpriteResource::is (std::size_t u) const noexcept { return u == 2; }
std::shared_ptr< const Abstract > makeMesh () { return std::make_shared< MeshResource >("mesh"); }
std::shared_ptr< const Abstract > makeSprite () { return std::make_shared< SpriteResource >("sprite"); }
```

`bench.cpp`:

```cpp
// The per-cycle, per-Visual step of Component::Visual::processLogics() while no animator exists:
// before group A: weak_ptr::expired() then dynamic_cast< const SkeletalDataTrait * >(lock().get());
// after: lock() once, then renderable->skeletalData() (a virtual call).
#include <benchmark/benchmark.h>
#include <vector>
#include "hierarchy.hpp"
namespace {
constexpr int Visuals = 1000;
std::vector< std::shared_ptr< const Abstract > > owners (bool mesh) {
	std::vector< std::shared_ptr< const Abstract > > v; v.reserve(Visuals);
	for ( int i = 0; i < Visuals; ++i ) { v.push_back(mesh ? makeMesh() : makeSprite()); }
	return v;
}
template< bool Mesh > void BeforeDynamicCast (benchmark::State & state) {
	const auto own = owners(Mesh);
	std::vector< std::weak_ptr< const Abstract > > weak(own.begin(), own.end());
	for ( auto _ : state ) {
		for ( const auto & w : weak ) {
			if ( !w.expired() ) {
				if ( const auto * s = dynamic_cast< const SkeletalDataTrait * >(w.lock().get()) ) { benchmark::DoNotOptimize(s->hasSkeletalData()); }
			}
		}
	}
	state.SetItemsProcessed(state.iterations() * Visuals);
}
template< bool Mesh > void AfterVirtualAccessor (benchmark::State & state) {
	const auto own = owners(Mesh);
	std::vector< std::weak_ptr< const Abstract > > weak(own.begin(), own.end());
	for ( auto _ : state ) {
		for ( const auto & w : weak ) {
			if ( const std::shared_ptr< const Abstract > r = w.lock(); r != nullptr ) {
				if ( const auto * s = r->skeletalData() ) { benchmark::DoNotOptimize(s->hasSkeletalData()); }
			}
		}
	}
	state.SetItemsProcessed(state.iterations() * Visuals);
}
}
BENCHMARK(BeforeDynamicCast< true >)->Name("Before_dynamic_cast/MeshResource(success)");
BENCHMARK(AfterVirtualAccessor< true >)->Name("After_skeletalData/MeshResource(success)");
BENCHMARK(BeforeDynamicCast< false >)->Name("Before_dynamic_cast/SpriteResource(failure)");
BENCHMARK(AfterVirtualAccessor< false >)->Name("After_skeletalData/SpriteResource(failure)");
```

`CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.25)
project(BenchRTTIGroupA CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED On)
set(CMAKE_BUILD_TYPE Release)
include(FetchContent)
set(BENCHMARK_ENABLE_TESTING Off CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS Off CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_INSTALL Off CACHE BOOL "" FORCE)
FetchContent_Declare(googlebenchmark GIT_REPOSITORY https://github.com/google/benchmark.git GIT_TAG v1.9.1)
FetchContent_MakeAvailable(googlebenchmark)
add_library(hierarchy SHARED hierarchy.cpp)
target_compile_options(hierarchy PRIVATE -O3 -march=x86-64 -fvisibility=hidden -fno-exceptions)
add_executable(bench bench.cpp)
target_compile_options(bench PRIVATE -O3 -march=x86-64 -fvisibility=hidden -fno-exceptions)
target_link_libraries(bench PRIVATE hierarchy benchmark::benchmark benchmark::benchmark_main)
```
