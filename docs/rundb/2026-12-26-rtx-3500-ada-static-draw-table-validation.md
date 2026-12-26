---
id: 2026-12-26-rtx-3500-ada-static-draw-table-validation
title: The static draw table on Windows - build, scenes, images per second before and after
date: 2026-12-26
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "NVIDIA RTX 3500 Ada Generation Laptop GPU (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release (the measurement); Release and Debug (the scenes)
heads:
  projet-alpha: main@ce23f51c
  emeraude-engine: after = develop@64e1a160; before = develop@80d3432d
  emeraude-base: develop@1dc471f
  projet-alpha.data: main@d4ec38c
idle: true (no other instance, no build)
supersedes: []
tags: [validation, scenes, render-lists, rendering-thread, performance]
---

# The static draw table on Windows

## Goal

Is a static object missing, wrongly selected or frozen on Windows once the lists are selected in the table (scenes doc 30), and what
does the table gain there.

## Setup

- MSVC 14.44, reconfigured. Scenes: `--window-less`, ray-traced lane, `VK_LAYER_KHRONOS_validation` proven loaded.
- Explosions: `game-logic`, action `spawn-explosion` 6 times 0.4 s apart, 3 launches.
- Measurement: `terrain`, no layer, 1280x720, 460 m, camera still, perceptual quality factor held at 1, before and after alternated; two
  windows per launch. ⚠️ The first one is 85 to 89 s after the launch: at 40 s the scene is still loading on this machine.
- Time per image: about 1300 stack samples of the rendering thread over 12 s, in a separate window.

## Results

Builds: Release and Debug 0 error, 0 warning. clang-tidy: 24 TUs, 0 finding on the changed lines. cppcheck: 11 engine TUs, 0 finding.

| Scene | Frames | Publications inside a frame, mean / max | Static entities / active | Settled / instances / blocks / live / sorts |
|---|---|---|---|---|
| `terrain` | 240 | 6.42917 / 16 | 14002 / 32 | 13970 / 79638 / 219 / 0 / 1 |
| `city` | 957 | 1.71369 / 14 | 745 / 501 | 232 / 428 / 4 / 48 / 0 |
| `citadel` | 782 | 1.789 / 4 | 754 / 32 | 722 / 2082 / 12 / 19 / 1 |
| `sponza` | 1432 | 0.800279 / 169 | 165 / 27 | 137 / 137 / 3 / 1 / 0 |
| `game-logic` | 14870 | 0.31076 / 4 | 153 / 2 | 151 / 151 / 3 / 0 / 0 |
| `game-logic` (Debug) | 9320 | 0.496459 / 3 | 142 / 2 | 140 / 140 / 3 / 0 / 0 |
| `labyrinth` (Debug) | 1236 | 1.19984 / 49 | 665 / 548 | 117 / 117 / 2 / 0 / 0 |

These and the 3 explosion launches: exit 0, 0 `VUID-`, 0 `[Error]`, 0 overwritten frame, no line `changed without asking for its
publication`. The captures show nothing missing.

| Launch | Images/s | Rendering thread, % of a core | Logic thread | GPU load, mean of 13 readings |
|---|---|---|---|---|
| before 1 | 62.39, 60.59 | 98.2, 98.7 | 2.1, 3.4 | 86.5, 82.8 |
| after 1 | 68.79, 68.74 | 66.4, 67.4 | 3.1, 2.3 | 100, 100 |
| before 2 | 59.75, 59.28 | 97.9, 98.2 | 2.9, 3.4 | 81.5, 81.3 |
| after 2 | 74.07, 74.03 | 71.6, 75.8 | 3.4, 2.6 | 100, 100 |

| Launch | `populateRenderLists()` | `populateShadowCastingRenderList()` | Both, per image |
|---|---|---|---|
| before 1 | 5.11 +/- 0.45 ms | 2.94 +/- 0.37 ms | 8.04 ms |
| after 1 | 1.14 +/- 0.22 ms | 0.70 +/- 0.17 ms | 1.84 ms |
| before 2 | 5.59 +/- 0.47 ms | 2.89 +/- 0.37 ms | 8.49 ms |
| after 2 | 0.99 +/- 0.20 ms | 0.67 +/- 0.16 ms | 1.66 ms |

(sampling error at 2 sigma)

Pictures at that camera, mean difference on 255: 0.81 between the versions (0.01 % of the pixels over 20), 1.31 between two launches of the
version before (0.06 %).

## Observations

- **60.5 to 71.4 images per second** (mean of the windows, +18 %): the rendering thread was the limit on this machine, the GPU is now. In the version
  after, the thread is most often found waiting for a fence.
- The two launches of the version after differ by 7.6 %, the GPU at 100 % in both (about 120 W against 127 W). Not explained: read the gain as
  +10 to +25 %.
- Sampling slowed the version before (62 to 56 and 60 to 54.5 images/s), not the version after: its milliseconds are a little high.
- One launch of `city`, with the layer, had a warmer light (mean colour of the pavement 107/104/130 instead of 73/95/131, the same
  objects). Not reproduced: new, old, new, old, 8 pictures each over 30 s agree within 0.4 level. The scene follows the real clock,
  which may explain it; the cause is not established.
- The octree dump written at the shutdown no longer lists the static entities: the rendering octree holds the nodes only.
- Not run: the Intel GPU, the screen-space lane, a window, a moving camera, a draw distance or a shadow setting changed live,
  AddressSanitizer, the base suite.

## References

- Scenes doc 30. Runs `2026-12-26-rtx-3070-ti-static-draw-table`, `2026-12-26-apple-m6-static-draw-table-validation`.
