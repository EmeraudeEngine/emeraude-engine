---
id: 2026-12-27-rtx-3500-ada-physics-octree-index-and-pair-boxes
title: The physics octree knows the sector of each body, the box of a body is computed once per step, on Windows - the logic cycle before and after
date: 2026-12-27
kind: ab
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release, MSVC 14.44 (Debug compiled only)
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: before = develop@bc25d498; after = develop@4f4cfde3
  emeraude-base: develop@1026c92
  projet-alpha.data: main@4972705
idle: true (CPU read before each launch, 0 to 8 % but 15 and 18 % before two of them, whose values are those of their neighbours; GPU 0 to 4 %)
supersedes: []
tags: [windows, performance, cpu, logic-thread, octree, physics, broad-phase, validation]
---

# The physics octree knows the sector of each body, the box of a body is computed once per step, on Windows

## Goal

Whether the gain measured on Linux (`2026-12-26-rtx-3070-ti-physics-octree-index-and-pair-boxes`) is there on Windows, with the same physics. MSVC compiles the change for
the first time.

## Setup

- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, CEF on, no layer, one instance at a time, three launches of each version, alternated; one long
  launch of the new version. Mean of the `logicsTask : N ms` lines over the same cycles.
- `game-logic`: the cycle counter of the logic thread over 8 s, from 9 s after the load, three launches of each version, alternated.
- Physics: `tools/physics-bench.py` of projet-alpha, 30 s of simulation, one after the other (the `recordingFile` of the two results differ).

## Results

| Cycles | Before | After | Medians |
|---|---|---|---|
| 11 to 40 | 225.9, 268.0, 233.4 | 51.5, 49.1, 51.5 | -78 % |
| 41 to 80 | 234.8, 269.3, 240.5 | 54.3, 52.0, 52.6 | -78 % |
| 81 to 120 | 296.9, 354.5, 303.2 | 93.3, 91.1, 93.5 | -69 % |

Later cycles, after only: 118.1 (200 to 240), 143.1 (300 to 340), 116.6 (500 to 540), 129.2 (700 to 740), 161.3 ms (895 to 935).

| | Before | After |
|---|---|---|
| Logic thread in `game-logic`, ms per cycle | 1.976, 1.998, 1.986 | 0.792, 0.801, 0.821 |
| Longest answer of the console after the cycle 120, s | 0.275 to 0.338 | 0.109 to 0.121 |

Physics: 58 stations, 1800 common cycles, 348 quantities, 0 differs.

Scenes with the layer proven: `game-logic` with three explosions, `city`, `citadel`, `balls-of-steel`, `collision-debug`, `labyrinth`, then three scenes in one process:
0 `VUID-`, 0 `[Error]`, exit 0.

Build: Release and Debug 0 error, 0 warning. clang-tidy 0 on the changed lines (8 TUs), cppcheck 0 (3 TUs).

NOT run: AddressSanitizer, Debug at runtime, the Intel GPU, the screen-space lane, a windowed launch, the old version beyond the cycle 125.

## Observations

- The gain is the one of Linux. The second launch of the old version is slower than the two others; the cause was not looked for.

## References

- `docs/subsystems/scenes/24-octree-storage-and-traversal-scenes-octreesector-hpp.md`, `docs/subsystems/physics/02-physics-specific-rules.md` (step 2).
