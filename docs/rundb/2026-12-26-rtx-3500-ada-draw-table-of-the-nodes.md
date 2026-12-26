---
id: 2026-12-26-rtx-3500-ada-draw-table-of-the-nodes
title: The nodes in the draw table on RTX 3500 Ada - scenes clean, 10 000 balls 2.2 times faster
date: 2026-12-26
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD, not selected)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release (the measurement); Release and Debug (the scenes)
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: after = develop@fa4c4439; before = develop@d843b17a
  emeraude-base: develop@d47426b
  projet-alpha.data: main@d4ec38c
idle: true (CPU 0 to 5 % before the launches, one reading at 22 %; GPU 0 to 4 %)
supersedes: []
tags: [validation, scenes, render-lists, rendering-thread, performance]
---

# The nodes in the draw table on RTX 3500 Ada

## Goal

Whether the draw table of the nodes (scenes doc 30) builds, draws the same scenes and costs less on Windows.

## Setup

- Release and Debug; clang-tidy and cppcheck on the touched files; ray-traced lane, `--window-less`.
- Scenes: `VK_LAYER_KHRONOS_validation` proven loaded in each, 14 launches (12 Release, 2 Debug).
- Measurements: no layer, before and after alternated. `balls-of-steel` with `balls=10000,lighting=false`: 3 launches of each after a warm-up, one
  window of 6 s starting 6 s after `Player control registered !`. `terrain` with `day-duration=100000,start-phase=25`: 2 launches of each, two windows
  per launch, 86 to 95 s after the launch.

## Results

Builds: 0 error, 0 warning. clang-tidy: 16 TUs, 0 finding on the changed lines. cppcheck: 13 TUs, 0 finding.

Scenes: 14 launches, exit 0, 0 `VUID-`, 0 `[Error]`, 0 overwritten frame, 0 "changed without asking for its publication". Draw table (settled entities /
instances / blocks / sorts; entities published at every cycle):

| Scene | Settled | Published |
|---|---|---|
| `game-logic` after 6 explosions, 3 launches | 161 / 161 / 3 / 0, 148 / 148 / 3 / 0, 134 / 134 / 3 / 0 | 121, 113, 107 |
| `city` | 232 / 428 / 4 / 0 | 149 |
| `citadel` | 722 / 2082 / 12 / 1 | 121 |
| `sponza` | 137 / 137 / 3 / 0 | 1 |
| `terrain` | 13970 / 79638 / 219 / 1 | 0 |
| `balls-of-steel` | 0 / 0 / 0 / 0 | 1000 |
| `particles` | 1 / 1 / 1 / 0 | 3 |
| `beams` | 0 / 0 / 0 / 0 | 5 |
| `animation-debug` | 1 / 2 / 1 / 0 | 7 |
| `collision-debug` | 27 / 46 / 1 / 0 | 117 |
| `game-logic`, Debug | 147 / 147 / 3 / 0 | 159 |
| `labyrinth`, Debug | 117 / 117 / 2 / 0 | 0 |

Pictures compared by eye with those of an earlier version: nothing missing, doubled or frozen. No pixel comparison. `city` was at night against a picture in
daylight, `game-logic` is mostly dark: an absent object there could escape.

`balls-of-steel`, 10 000 unlit balls:

| Launch | Images/s | GPU load | GPU clock | Power | Rendering thread | Logic thread |
|---|---|---|---|---|---|---|
| before 1 | 117.1 | 38.3 % | 1156 MHz | 30 W | 98.7 % | 96.1 % |
| after 1 | 258.4 | 41.4 % | 2445 MHz | 78 W | 98.9 % | 99.7 % |
| before 2 | 117.3 | 37.8 % | 1159 MHz | 28 W | 98.2 % | 97.1 % |
| after 2 | 259.9 | 41.2 % | 2445 MHz | 77 W | 98.7 % | 99.2 % |
| before 3 | 118.7 | 37.4 % | 1170 MHz | 33 W | 99.2 % | 97.9 % |
| after 3 | 261.1 | 41.4 % | 2445 MHz | 78 W | 97.9 % | 98.2 % |

Median 117.3 to 259.9 images per second, 2.2 times more.

`terrain`, GPU at 100 % in every window: before 72.6 / 72.4 and 71.5 / 71.4, after 73.7 / 73.8 and 70.2 / 70.1 images per second; rendering thread 73 / 72 and
70 / 70 %, then 74 / 73 and 69 / 67 %. No change beyond the spread between two launches.

## Observations

- The GPU loads of the two versions do not compare: before, the GPU of this laptop ran at half its clock.
- The rendering thread still fills its core in the scene of the balls: it stays the limit there.
- No launch of 8 with the balls stayed stuck, but no command that takes the scene exclusively was sent: this says nothing of the freeze
  (`docs/caution-points.md` § *a saturated logic thread kept the main thread out*).
- One launch was ended by its PID after the measuring script itself failed (it was a warm-up, in no table).
- Not tested: Intel UHD, the screen-space lane, a window, the lit balls.

## References

- The same check on the Apple M6: `2026-12-26-apple-m6-draw-table-of-the-nodes.md`; on Linux: `2026-12-26-rtx-3070-ti-draw-table-of-the-nodes.md`.
