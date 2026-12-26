---
id: 2026-12-26-rtx-3070-ti-static-draw-table
title: The render lists of the static entities selected in a table kept from one frame to the next
date: 2026-12-26
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@46adbd9f
  emeraude-engine: before = develop@b5b12a2e; after = develop@b5b12a2e + the static draw table (uncommitted when measured)
  emeraude-base: develop@aa9b811
idle: true (no build and no other test instance; the IDEs of the desktop session were open and idle, a few percent of a core)
supersedes: []
tags: [scenes, render-lists, rendering-thread, performance]
---

# The render lists of the static entities selected in a table kept from one frame to the next

## Goal

What `Scenes::StaticDrawTable` (scenes doc 30) saves on the rendering thread, and whether the lists and the pictures stay the same.

## Setup

- `terrain`, `day-duration=100000,start-phase=25`, ray-traced lane, `--window-less` 1280×720, no validation layer, camera still at 460 m, perceptual quality factor held at 1. The table holds 13 970 entities,
  79 638 instances, 219 blocks; no live entity.
- Three alternated launches per version, three windows of 6 s per launch, the first one 40 s after the launch.
- The same again with the process pinned on the efficiency cores (`taskset -c 16-31`), to stand for a slower processor.
- Time per function: `perf` with frame pointers, share of the rendering thread's samples × its CPU time per image. The "before" is the profile of 3eba8e3f, whose list functions are the ones of b5b12a2e.
- Pictures: `terrain`, `citadel`, `city`, `sponza`, five pictures per version, 22 s after the camera is there, automatic exposure.
- Lists: a temporary probe (removed) selected every entity again in every list of every frame, without the table, and compared.

## Results

Time per image, rendering thread, `terrain`:

| Function | Before | After |
|---|---|---|
| `Scene::populateRenderLists()` | 2.68 ms | 0.48 ms |
| `Scene::populateShadowCastingRenderList()` | 1.71 ms | 0.33 ms |
| `StaticDrawTable::applyChanges()` | — | 0.01 ms |
| Together | 4.39 ms | 0.82 ms |

Images per second, the three windows of each launch, all the cores (the GPU is 100 % busy in every window):

| Launch | Before | After |
|---|---|---|
| 1 | 65.1, 70.8, 70.9 | 63.0, 69.3, 68.9 |
| 2 | 63.3, 68.6, 68.5 | 72.1, 71.7, 71.8 |
| 3 | 64.8, 70.4, 70.2 | 64.3, 70.1, 70.1 |

On the efficiency cores:

| Launch | Before: images/s | Rendering thread, % of a core | GPU busy | After: images/s | Rendering thread | GPU busy |
|---|---|---|---|---|---|---|
| 1 | 57.9, 57.5, 58.2 | 100.1, 100.1, 100.0 | 85, 86, 84 % | 68.6, 69.1, 69.1 | 62.9, 63.4, 63.2 | 100 % |
| 2 | 64.6, 66.2, 57.4 | 90.6, 97.4, 100.1 | 100, 83, 81 % | 64.4, 71.4, 71.3 | 62.4, 63.6, 64.1 | 100 % |
| 3 | 56.2, 56.9, 56.9 | 97.0, 100.2, 99.9 | 77, 82, 81 % | 65.7, 65.9, 63.8 | 65.1, 64.3, 64.6 | 100 % |

Median of the nine windows: 57.5 before, 68.6 after.

Pictures, mean difference per channel on 255, closest pair:

| Scene | before / before | after / after | after / before |
|---|---|---|---|
| `terrain` (the camera's scene is alive: wind, clouds) | 8.077 | 7.980 | 2.873 |
| `citadel` | 0.148 | 0.149 | 0.092 |
| `sponza` | 0.747 | 0.745 | 0.016 |
| `city`, two launches of each | 0.107 | 0.146 | 0.088 to 0.125 |

Lists: 33 scenes in Release, 15 of them again with the validation layer: 0 difference where nothing is being changed, 0 `VUID-`. While every instance's distances were rewritten through the console (about 300 changes per
scene): 21 lists on `terrain`, 86 on `citadel`, 54 on `city` differ for one or two frames, each one on an entity whose change was still to be published.

Sanitizers: AddressSanitizer + UBSan (clang) on `game-logic` (explosions) then `terrain`, and on `citadel`: 0 error, 2357 bytes leaked, 2301 in the system's D-Bus library and 56 in a module already unloaded, none in the engine.
ThreadSanitizer (software renderer, few frames: 5 measured on `citadel`) on the same scenes: 0 report.

A defect older than the table, found by a later launch of the same check: heap-use-after-free on the coordinates of a NODE removed while a frame
is drawn (`game-logic`, the exploded barrels). 3 launches out of 4 before the correction (`Scene::keepRemovedNode()`), 0 out of 8 after.

## Observations

- **At full speed the images per second do not move, nor does the CPU share of the rendering thread (63 to 64 % on both sides)**: the GPU is full, and the driver waits for it ACTIVELY. The time spent in
  `libnvidia-glcore` and `clock_gettime` goes from 29 to 63 % of the thread's samples. On a GPU-bound scene the CPU share of the thread says nothing: read the time of the functions.
- On the efficiency cores the limit moves from the processor to the GPU.
- One window of `before 2` on the efficiency cores is at 66: not explained.

## References

- Scenes doc 30; item `render-lists-rebuilt-every-frame-cpu-cost`; runs `2026-12-25-rtx-3070-ti-terrain-render-and-logic-threads`, `2026-12-26-rtx-3070-ti-static-entities-at-rest-again`.
