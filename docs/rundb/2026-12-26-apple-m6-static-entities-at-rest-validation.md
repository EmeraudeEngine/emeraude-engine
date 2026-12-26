---
id: 2026-12-26-apple-m6-static-entities-at-rest-validation
title: The static entities at rest on Apple M6 - build, scenes, logic thread before and after
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (the measurement); Release and Debug (the scenes)
heads:
  projet-alpha: main@46adbd9
  emeraude-engine: after = develop@b5b12a2e; before = develop@4cea5a80 (the sources of 3eba8e3f, an empty diff of src and cmake)
  emeraude-base: develop@aa9b811
idle: true (load average 1.5 to 3.5, no other heavy process)
supersedes: []
tags: [validation, scenes, logic-thread, performance]
---

# The static entities at rest on Apple M6

## Goal

Does anything stay frozen on macOS once a static entity with nothing to do is at rest (scenes doc 29), and what does it gain there.

## Setup

- Scenes: `--window-less`, screen-space lane, `VK_LAYER_KHRONOS_validation` proven loaded.
- Measurement: `terrain`, no layer, 460.3 m, perceptual quality factor held at 1. A warm-up launch per version, then before, after, before, after; two windows of 6 s per launch.

## Results

Builds: Release and Debug 0 error, 0 warning.

| Scene | Static entities | Active | Logic cycles/s |
|---|---|---|---|
| `terrain` (Release) | 14002 | 32 | 59.9 |
| `city` (Release) | 745 | 501 | 60.1 |
| `labyrinth` (Release) | 665 | 548 | 60.1 |
| `game-logic` (Release) | 168 | 2 | 59.8 |
| `asset-loader` (Release) | 2 | 1 | 60.1 |
| `geometry-loader` (Release) | 2 | 1 | not measured |
| `game-logic` (Debug) | 146 | 2 | 30.9 |
| `labyrinth` (Debug) | 665 | 548 | 60.0 |
| `paths` (Debug) | 8 | 8 | 59.9 |

All nine: 0 `VUID-`, 0 `[Error]`, exit 0. Debug: no line `changed without asking for its publication`. `geometry-loader`: each change of geometry or of material shows in the next picture; two pictures
with no change are identical. The sea moves between two pictures 2 s apart (mean difference 2.46 on 255 in the lower half). The clouds move as before: 0.087, 0.157, 0.430 before and 0.086, 0.154, 0.429 after,
at 2, 4 and 30 s. Highest memory peak 6250 MB (`terrain`), the swap did not move.

| Launch | Images/s | Logic thread, % of a core | Rendering thread | Cycles over budget |
|---|---|---|---|---|
| before 1 | 41.6, 41.6 | 77.0, 77.2 | 50.3, 50.7 | 0, 0 |
| after 1 | 42.3, 42.2 | 1.1, 1.1 | 43.2, 43.0 | 0, 0 |
| before 2 | 41.6, 41.6 | 78.4, 78.3 | 52.9, 52.5 | 0, 0 |
| after 2 | 42.0, 42.3 | 1.1, 1.1 | 44.4, 44.1 | 0, 0 |

Static analysis: clang-tidy 0 finding in the engine; cppcheck 2.23.0 (the project pins 2.22.0) 0 on the 11 engine TUs, not a clean verdict: it gave up a TU of the testbed. Include-what-you-use asks for
`<string_view>` in six files that do not name it, before the change as after, and for `<ranges>` to leave `AbstractEntity.cpp`, which uses `std::ranges`.

## Observations

- The logic thread was NOT over its budget here before: the gain is three quarters of a core, not the pace of the world.
- The rendering thread loses 7 to 10 points of a core, the images per second gain 1 to 2 %.
- `game-logic` in Debug runs at half pace (528 warnings, median 18.4 ms). No Debug version of before was run: whether the change has a part in it is unknown. Release holds 59.8.
- Not proven: the absence of a lost request on a weakly ordered processor. Few entities were asked for from another thread, ThreadSanitizer was not run there.

## References

- Scenes doc 29. Run `2026-12-26-rtx-3070-ti-static-entities-at-rest-again`.
