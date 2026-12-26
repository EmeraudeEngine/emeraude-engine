---
id: 2026-12-26-apple-m6-physics-octree-index-and-pair-boxes
title: The physics octree knows the sector of each body, the box of a body is computed once per step, on Apple M6 - the logic cycle before and after
date: 2026-12-26
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91), as read by the previous run of the same day"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (Debug compiled only)
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: before = develop@bc25d498; after = develop@4f4cfde3
  emeraude-base: develop@1026c92
idle: true for the durations (no build, no other instance; a terminal at 9 to 12 % of a core on both sides, load from 2.9 down to 1.7, 75 % of the memory free)
supersedes: []
tags: [macos, performance, cpu, logic-thread, octree, physics, broad-phase, validation]
---

# The physics octree knows the sector of each body, the box of a body is computed once per step, on Apple M6

## Goal

Whether the gain measured on Linux (`2026-12-26-rtx-3070-ti-physics-octree-index-and-pair-boxes`) is there on macOS, with the same physics.

## Setup

- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, CEF on, frame limit 0, no layer, one instance at a time. Three launches of each version, alternated,
  after one warm-up launch of each; one long launch of the new version. Mean of the `logicsTask : N ms` lines over the same cycles.
- `game-logic`: CPU time of the logic thread over 8 s, from 9 s after the load (481 to 482 cycles).
- Physics: `tools/physics-bench.py` of projet-alpha, 30 s of simulation, one launch of each, one after the other (the `recordingFile` of the two results differ).
- The screen-space lane.

## Results

| Cycles | Before | After | Medians |
|---|---|---|---|
| 11 to 40 | 120.8, 121.2, 129.3 | 24.9, 25.5, 25.4 | -79 % |
| 41 to 80 | 131.2, 132.2, 141.7 | 25.2, 25.9, 25.7 | -81 % |
| 81 to 120 | 170.7, 172.6, 183.7 | 65.4, 66.1, 66.3 | -62 % |

Later cycles, after only: 94.2 (200 to 240), 115.2 (300 to 340), 92.2 (500 to 540), 100.2 (700 to 740), 113.2 ms (895 to 935).

| | Before | After |
|---|---|---|
| Logic thread in `game-logic`, ms per cycle | 4.49, 4.42 | 2.57, 2.49 |
| Pictures per second with 10 000 balls, over the same 28 s | 324, 326, 328 | 233, 235, 236 |

Physics: 58 stations, 1800 common cycles, 348 quantities, 0 differs; the two recorded series are equal.

Scenes with the layer proven: `game-logic` with three explosions, `city`, `citadel`, `balls-of-steel`, `collision-debug`, `labyrinth` then two other scenes: 0 `VUID-`,
0 `[Error]`, exit 0.

Build: Release and Debug 0 error, 0 warning. clang-tidy 0 on the changed lines (7 TUs), cppcheck 0 (2 TUs). include-what-you-use asks for `<string_view>` in
`OctreeSector.hpp` and `Scene.hpp`, for `Graphics/Renderable/Abstract.hpp` instead of its forward declaration in `Scene.hpp`, and for a header of libc++ in
`Scene.physics.cpp`: none of these lines was touched by the change.

NOT run: the sanitizers, Debug at runtime, a windowed launch, the old version beyond 28 s.

## Observations

- The gain is the one of Linux.
- The pictures per second go down by 28 % over the same 28 s. The two versions do not show the same thing in that window: 159 to 170 cycles are done before, 359 to 369
  after. The cause was not looked for; a comparison over the same CYCLES would tell a cost from a different view.
- `game-logic` runs on the slow cores there: do not compare its absolute values with Linux.

## References

- `docs/subsystems/scenes/24-octree-storage-and-traversal-scenes-octreesector-hpp.md`, `docs/subsystems/physics/02-physics-specific-rules.md` (step 2).
