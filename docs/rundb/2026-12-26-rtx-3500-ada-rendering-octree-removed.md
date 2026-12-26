---
id: 2026-12-26-rtx-3500-ada-rendering-octree-removed
title: The rendering octree removed and the logic thread waiting through CyclePacer, on Windows - logic cycle, physics, nine scenes, pace and stops
date: 2026-12-26
kind: ab
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD, not selected)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release (Debug compiled only)
heads:
  projet-alpha: before = main@d9fcc0d6; after = main@3c9886d2
  emeraude-engine: before = develop@a7e7ca1c; after = develop@e357ab16
  emeraude-base: before = develop@bff6350; after = develop@1026c92
  projet-alpha.data: main@4972705
idle: true (CPU 0 to 5 %, GPU 0 to 5 % before the measurements; two launches of the second series of answers read 20 % CPU at their start)
supersedes: []
tags: [windows, scenes, octree, logic-thread, physics, pace, performance, validation]
---

# The rendering octree removed and CyclePacer, on Windows

## Goal

Whether the removal measured on Linux and macOS (`2026-12-26-rtx-3070-ti-rendering-octree-removed`, `2026-12-26-apple-m6-rendering-octree-removed`) gives the same on
Windows, and whether `PlatformSpecific::CyclePacer`, a plain `sleep_until` there, leaves the pace of the cycles as it was. First compilation of that class by MSVC.

## Setup

- `--window-less`, ray-traced lane, MSVC 14.44. No other code differs between the two sides than this lot, a renamed constant of emeraude-base and the gate script.
- Logic cycle: `balls-of-steel` with `balls=10000,lighting=false`, no layer, alternated. Mean of the `logicsTask : N ms` lines, no command sent before the 125th.
- Answers: 15 `Camera.getActive()` per launch, sent after the 125th line; then a second series with the first command 4 s after the end of the load, as in
  `2026-12-26-rtx-3500-ada-saturated-logic-thread-lock`, 4 launches of each version.
- Physics: `tools/physics-bench.py` of projet-alpha, one launch of each, `--compare`.
- Scenes: `VK_LAYER_KHRONOS_validation` proven loaded in each: `game-logic` (3 `spawn-explosion`), `city`, `citadel`, `balls-of-steel`, `light-and-shadow-debug`,
  `collision-debug`, `labyrinth`, `reflexion-debug`, `default`.

## Results

Builds: Release and Debug, 0 error, 0 warning. clang-tidy: 30 TUs, 0 finding on the changed lines. cppcheck: 0 finding on 30 TUs. hidden-names: 0.

Mean length of a logic cycle, ms:

| Launch | Cycles 11 to 40 | 41 to 80 | 81 to 120 |
|---|---|---|---|
| before 0 | 276.07 | 287.93 | 357.86 |
| before 1 | 289.08 | 308.65 | 393.23 |
| after 1 | 239.98 | 253.35 | 326.91 |
| before 2 | 273.08 | 277.69 | 346.54 |
| after 2 | 241.86 | 252.83 | 319.25 |
| before 3 | 276.58 | 294.35 | 366.02 |
| after 3 | 239.97 | 250.32 | 319.01 |
| means | 278.7 to 240.6 (-13.7 %) | 292.2 to 252.2 (-13.7 %) | 365.9 to 321.7 (-12.1 %) |

Answers, s:

| Series | Before, median | Before, worst | After, median | After, worst |
|---|---|---|---|---|
| after the 125th line | 0.276 to 0.336 | 0.330 to 0.392 | 0.239 to 0.248 | 0.294 to 0.322 |
| 4 s after the load | 0.130 to 0.151 | 0.142 to 0.242 | 0.106 to 0.128 | 0.118 to 0.230 |

Physics: 58 stations, 348 quantities compared, 1800 common cycles, 0 differs.

Scenes: nine times exit 0, 0 `VUID-`, 0 `[Error]`, 0 contract violation, 0 overwritten frame, the journal closed properly. One picture of each looked at, without a
picture of before.

Pace, `city`, 30.02 s, one launch each: before 1801 cycles (59.993 per second), after 1802 (60.026); no cycle over 16.66 ms.

Stop: `beams`, 3 s after the load, 5 launches: exit 0, in 0.42 to 0.47 s, the journal closed properly.

## Observations

- An answer takes about a logic cycle: sent later, when a cycle is longer, it waits longer. The two series are not to be compared with each other.
- The first launch of each version in the second series did not end its load within 12 s and was stopped: both journals stop before any scene load, at the line of the
  CEF cache root, right after 40 minutes of static analysis. A cold disk cache is suspected, not proven; the 8 launches after them passed.
- Not run: the Intel GPU, the screen-space lane, a visible window, the re-filing of a child moved by its parent on its own.

## References

- Scenes doc 24 § *The rendering octree is gone*, platformspecific doc 06.
