---
id: 2026-12-25-rtx-3070-ti-static-entities-at-rest
title: The static entities at rest — the logic thread before and after
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@46adbd9f
  emeraude-engine: develop@3eba8e3f + the working tree of the lot this run verifies (not committed when it ran); before = develop@0c012167, the same sources (the commit in between is documentation)
  emeraude-base: develop@aa9b811
idle: true for the A/B (no build, no other test instance; the desktop session was open, one of its applications took 59 % of a core as the second "after" launch started)
supersedes: []
tags: [scenes, logic-thread, performance, concurrency]
---

# The static entities at rest — the logic thread before and after

## Goal

What the logic thread costs once a static entity with nothing to do is neither visited nor published (scenes topic 29), and whether anything stays frozen.

## Setup

- A/B: `terrain`, `day-duration=100000,start-phase=25`, ray-traced lane, `--window-less` 1280×720, no validation layer, camera still at 460 m, perceptual quality factor held at 1. Launches in the order
  before, after, before, after; two windows of 6 s per launch. CPU: user and system time of each thread over the window. Cycles over budget: the warnings of `Core::logicsTask()` in the window.
- Pictures: `sponza`, `labyrinth`, exposure pinned, four pictures per version.
- Functional: 16 scenes with the validation layer (Release: `beams`, `paths`, `offscreen-rendering`, `geometry-loader`, `game-logic`, `labyrinth`, `citadel`, `city`, `sponza`, `terrain`, `water-world`,
  `liminal`, `asset-loader`, `animation-debug`; Debug: `beams`, `offscreen-rendering`, `paths`, `game-logic`, `labyrinth`, `light-and-shadow-debug`, `sprite`). A temporary probe on `geometry-loader`: an entity at rest moved, scaled, turned, given a second visual, relieved of it, animated, emptied, replaced.
- ThreadSanitizer (Debug, llvmpipe, screen-space lane): the same probe three times then a change of scene; `city`.

## Results

`terrain` at 460 m, 14 002 static entities:

| Launch | Logic thread, % of a core | Cycles over budget in 6 s | Rendering thread | Images/s |
|---|---|---|---|---|
| before 1 | 100.1, 100.1 | 217, 187 | 67.8, 68.8 | 64.5, 70.3 |
| after 1 | 1.5, 1.3 | 0, 0 | 63.2, 63.8 | 64.3, 70.3 |
| before 2 | 97.9, 98.2 | 44, 46 | 66.6, 69.4 | 63.1, 70.2 |
| after 2 | 1.3, 1.2 | 0, 0 | 63.4, 63.2 | 64.4, 70.0 |

Static entities in the logic cycle, by `getStateSyncStatistics()`:

| Scene | Static entities | Active |
|---|---|---|
| `terrain` | 14 002 | 32 |
| `citadel` | 754 | 32 |
| `sponza` | 165 | 27 |
| `game-logic` | 137 to 145 | 2 to 5 |
| `city` | 745 | 501 |
| `labyrinth` | 665 | 548 (the scene holds 548 lights) |

Pictures, mean difference per channel on 255, the median of the pairs: `sponza` 0.310 before/before, 0.307 after/before; `labyrinth` 0.014 and 0.013.

Functional: 0 `VUID-`, the layer proven loaded, exit 0 everywhere. Every change of the probe shows in the next picture. Debug: no line `changed without asking for its publication`.

ThreadSanitizer: 0 report in both runs. 8 frames only were drawn on `city` in its window.

## Observations

- The images per second do not move: the rendering thread and the GPU set the pace here. The gain is the pace of the world, which slowed down past a debt of four cycles, and a free core.
- The rendering thread loses about 5 points of a core: its own work did not change, the cause was not searched.
- What stays active is what holds a light: `needsLogics()` is true by default.

## References

- `docs/subsystems/scenes/29-static-entities-at-rest.md`; item `scene-publication-republishes-every-entity-at-every-cycle`.
- Run `2026-12-25-rtx-3070-ti-terrain-render-and-logic-threads` (the profile that led here).
