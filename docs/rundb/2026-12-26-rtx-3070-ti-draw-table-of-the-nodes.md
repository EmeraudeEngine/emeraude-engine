---
id: 2026-12-26-rtx-3070-ti-draw-table-of-the-nodes
title: The nodes selected in the draw table - render lists, images per second, pictures before and after
date: 2026-12-26
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@ce23f51c
  emeraude-engine: before = develop@64e1a160; after = develop@64e1a160 + the nodes in the draw table (uncommitted when measured)
  emeraude-base: develop@1dc471f
idle: true (no build and no other test instance; the desktop session open and idle, a few percent of a core)
supersedes: []
tags: [scenes, render-lists, rendering-thread, performance, nodes]
---

# The nodes selected in the draw table

## Goal

What the rows of the nodes in `Scenes::DrawTable` (scenes doc 30) save on the rendering thread when thousands of objects move, whether
the current scenes lose anything, and whether the lists and the pictures stay the same.

## Setup

- `--window-less` 1280x720, no validation layer, ray-traced lane, one window of 6 s per launch, before and after alternated.
- `balls-of-steel balls=10000`: 10 000 moving nodes, `lighting=false` at 6 s, lit at 12 s.
- `city` and `game-logic` at 25 s; `terrain`, `day-duration=100000,start-phase=25`, at 40 s: the camera each scene starts with.
- "Without filing": a trial, the version after that no longer files the entities in the rendering octree, which nothing reads any more.
- Time per function: the same code built with frame pointers, `perf`, share of the thread's samples x its CPU time per image.

## Results

Images per second, one figure per launch:

| Scene | Before | After | Without filing |
|---|---|---|---|
| 10 000 balls, unlit | 270.7, 269.3, 270.8 | 484.8, 474.2, 475.6 | 491.6, 474.6, 494.4 |
| 10 000 balls, lit | 233.4, 238.9, 231.1 | 408.1, 402.1 (a third launch froze, see below) | 384.4, 395.1, 375.0 |
| `city` | 77.1, 78.1, 77.8 | 77.6, 77.7, 77.6 | |
| `game-logic` | 144.5, 142.0, 139.1 | 140.2, 141.6, 148.9 | |
| `terrain` | 56.4, 56.4 | 56.3, 56.1 | |

The GPU is busy at 50 to 53 % before and 87 to 99 % after with the balls, 100 % in the other scenes, both versions.

Rendering thread, time per image, 10 000 balls, unlit, one launch of each:

| Function | Before, 6 s | After, 6 s | Before, 20 s | After, 20 s |
|---|---|---|---|---|
| The whole image | 4.04 ms | 2.03 ms | 5.22 ms | 2.82 ms |
| `Scene::gatherRenderingCandidates()` | 0.42 ms | — | 0.50 ms | — |
| `Scene::populateRenderLists()` | 2.58 ms | 1.16 ms | 3.16 ms | 1.50 ms |
| `SceneMetaData::rebuild()` | 0.42 ms | 0.36 ms | 0.43 ms | 0.37 ms |

Logic thread: a cycle lasts 177 to 185 ms before, 181 to 183 after, 169 to 172 without filing (mean of the cycles 21 to 60, unlit).
`Scene::publishStateForRendering()` is about 1 % of it in both versions.

Lists: a temporary probe (removed) selected every entity again, one by one, in every list of every frame, and compared the instances,
their order, distances, boxes and coordinates. Two passes over 38 scenes, the second one on the final code over develop@d843b17a:
- first, about 122 000 lists: two differ, `game-logic` just after `spawn-explosion` (292 entries against 289, 283 against 282);
- second, about 230 000 lists: two differ, in one image of `animation-debug`, where a character fires (22 entries against 21).

Each time, the table still shows an entity the scene removed after the publication the frame draws: that is its contract.

Pictures, 4 per launch, 2 launches per version, 22 s after the scene is there, mean difference per channel on 255, closest pair (before / before and
after / after within one launch or across two, after / before across two):

| Scene | before / before | after / after | after / before |
|---|---|---|---|
| `citadel` | 0.058 | 0.114 | 0.078 |
| `sponza` | 0.555 | 0.435 | 0.000 |
| `terrain` (wind, clouds) | 2.599 | 2.770 | 0.415 |
| `light-and-shadow-debug` | 0.031 | 0.016 | 0.012 |
| `city`, its clock stopped at 0.45, two launches of one version | 1.954 | 1.980 | 1.405 |

`city` follows the real clock: at sunset, two launches 48 s apart already differ by 2.1, whatever the version. Hence the stopped clock.

Validation layer (`VK_LAYER_KHRONOS_validation`, proven loaded), pictures looked at, exit 0, 0 `VUID-`, one `[Error]` line per launch (no audio input
device on the machine):
- before the merge: `game-logic` with two explosions, `city`, `citadel`, `sponza`, `labyrinth`, `balls-of-steel`, `collision-debug`;
- over develop@d843b17a, projet-alpha main@d9fcc0d6, emeraude-base develop@d47426b: `particles`, `beams`, `paths`, `node-relation`, `animation-debug`,
  `terrain`, `game-logic` with two explosions, `light-and-shadow-debug`.

AddressSanitizer (clang, Release): 6 launches with explosions and scene changes, then 3 on the final code: 0 report but a leak of 2261 bytes in the
system's own libraries, there before. ThreadSanitizer (Debug, llvmpipe): `game-logic` with explosions then `city`, `collision-debug` then
`balls-of-steel`, 0 report, few frames.

## Observations

- **With 10 000 moving objects, 270 to 476 images per second unlit (+76 %), 233 to 405 lit (+73 %)**: the GPU becomes the limit. The scenes
  whose limit was already the GPU do not move.
- Filing the entities in the rendering octree costs about 6 % of a logic cycle for nothing now. In that scene the cycle is that of the
  physics octree (item `octree-refiling-saturates-the-logic-thread`).
- ⚠️ A saturated logic thread keeps its lock from the main thread: one launch in 18 stayed 190 s without finishing its load, others left
  the console without an answer. The version before does it too (item `saturated-logic-thread-starves-the-main-thread`). A first
  series was thrown away: an instance frozen this way ran beside the next ones.
- Not run: macOS, Windows, AMD, a moving camera, the screen-space lane.

## References

- Scenes doc 30, item `render-lists-rebuilt-every-frame-cpu-cost`, run `2026-12-26-rtx-3070-ti-static-draw-table`.
