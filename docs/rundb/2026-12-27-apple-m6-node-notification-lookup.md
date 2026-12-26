---
id: 2026-12-27-apple-m6-node-notification-lookup
title: A parent node finds the child that notifies it by its name, on Apple M6 - the logic cycle, the load, the closing and the pictures per second
date: 2026-12-27
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91), as read by an earlier run of 2026-12-26"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (Debug compiled only)
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: before = develop@4f4cfde3; after = develop@4f5b3625
  emeraude-base: develop@1026c92
idle: false (no build, no other instance; an updater took 98 % of a core at some moment of the first pair of launches, a terminal 8 to 17 % on both sides)
supersedes: []
tags: [macos, performance, cpu, logic-thread, nodes, observer, load-time, validation]
---

# A parent node finds the child that notifies it by its name, on Apple M6

## Goal

Whether the gains measured on Linux (`2026-12-26-rtx-3070-ti-node-notification-lookup`) are there on macOS, and whether the drop of the pictures per second found by
`2026-12-26-apple-m6-physics-octree-index-and-pair-boxes` is a cost or a different view.

## Setup

- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, no layer, one instance at a time, the settings of the earlier run. Three launches of each version
  up to the cycle 935 (order: before, after, after, before, before, after); two short launches of each for the load and the closing.
- Physics: `tools/physics-bench.py` of projet-alpha, 30 s of simulation, one after the other (the `recordingFile` of the two results differ).

## Results

Mean length of a cycle in ms:

| Cycles | Before | After | Medians |
|---|---|---|---|
| 300 to 340 | 104.5, 121.2, 108.0 | 104.2, 102.2, 118.4 | -3 % |
| 700 to 740 | 87.5, 103.0, 100.4 | 90.9, 91.6, 95.6 | -9 % |
| 895 to 935 | 104.0, 117.1, 116.7 | 98.4, 103.2, 102.2 | -12 % |

The launches of one version spread by about 15 %: only the last row shows no overlap between the two versions.

| | Before | After |
|---|---|---|
| Closing, from the command to the exit, s | 0.60, 0.61 | 0.24, 0.27 |
| Launch to the 45th cycle, s | 2.53, 2.56 | 1.72, 1.73 |
| Pictures per second, cycles 41 to 80 | 348.9, 347.7, 348.9, 349.6, 348.7 | 347.8, 349.2, 349.8, 350.8, 350.2 |
| Pictures per second, cycles 895 to 935 | 216.6, 218.0, 216.8 | 216.5, 219.1, 219.2 |

Physics: 58 stations, 1800 cycles, 348 quantities, 0 differs; the two series are equal.

Scenes with the layer proven (`game-logic` with three explosions, `collision-debug`, `labyrinth` then two other scenes): 0 `VUID-`, 0 `[Error]`, exit 0.

Build: Release and Debug 0 error, 0 warning. clang-tidy: the one finding kept on purpose. cppcheck 0 (1 TU), include-what-you-use 0, base suite 3104 passed, 0 failed.

NOT run: the sanitizers, Debug at runtime, a windowed launch.

## Observations

- The gain in the late cycles is a quarter to a third of the one of Linux (-37 % there). The walk of the children cost less here; what fills a late cycle on this machine
  was not profiled.
- At the same cycles the two versions give the same pictures per second, and the rate falls from 349 to 217 as the simulation advances. The drop of the earlier run
  (326 to 235 over the same 28 s) fits a simulation twice further, not a cost; the version of before that run was not measured over the same cycles.

## References

- `docs/subsystems/scenes/11-critical-points.md` § *A notification climbs by lookup, never by a walk of the children*.
