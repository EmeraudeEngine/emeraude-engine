---
id: 2026-12-25-rtx-3070-ti-terrain-render-and-logic-threads
title: The rendering and the logic thread on the forest of terrain - where their time goes when nothing moves
date: 2026-12-25
kind: measurement
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release + "-g -fno-omit-frame-pointer" (C and C++), a separate tree
heads:
  projet-alpha: main@46adbd9f
  emeraude-engine: develop@3eba8e3f
  emeraude-base: develop@aa9b811
idle: true (nothing above 9 % of a core besides the instance, no build and no other test instance; the desktop session was open)
supersedes: []
tags: [performance, cpu, render-thread, logic-thread, render-lists, vegetation]
---

# The rendering and the logic thread on the forest of terrain

## Goal

The Windows run of the same day found the rendering thread to be the limit on `terrain`. What does it do, what does the logic thread do, on a scene where nothing moves.

## Setup

`terrain`, `day-duration=100000,start-phase=25`, ray-traced lane, `--window-less` 1280×720, no validation layer, camera still at 460 and 760 m, perceptual quality factor held at 1. One launch. CPU time per
image: user and system time of each thread over 5 s, divided by the images. Then `perf record -F 1999 --call-graph fp` on the four busiest threads, 6 s per pose.

Two earlier launches of the same evening are discarded: another build was running (61 to 64 images/s at 460 m instead of 72). Their shares were the same within one point.

## Results

| | 460 m | 760 m |
|---|---|---|
| Images/s | 71.7 | 83.8 |
| Rendering thread, ms per image | 9.92 (71 % of a core) | 9.74 (82 %) |
| Logic thread | 100 % of a core | 100 % of a core |
| View lists | 3089 batches, 57 748 instances | 3234 batches, 60 875 instances |
| Shadow lists, 4 cascades | 2162 batches, 49 365 instances | 2151 batches, 48 629 instances |

Rendering thread, inclusive share, ms per image:

| | 460 m | 760 m |
|---|---|---|
| `Scene::populateRenderLists` | 27.0 %, 2.68 ms | 26.8 %, 2.61 ms |
| `Scene::populateShadowCastingRenderList` (in `Scene::castShadows`, 24 %) | 17.2 %, 1.71 ms | 17.3 %, 1.69 ms |
| `Scene::renderOpaque`, the engine's own part | 13.4 %, 1.33 ms | 14.4 %, 1.41 ms |
| Inside the driver (`libnvidia-glcore`), its caller lost for nearly all of it | 26.2 %, 2.60 ms | 25.7 %, 2.50 ms |

A fourth thread, inside the driver, takes 85 and 96 % of a core: it waits by spinning.

Logic thread, inclusive share at 460 m (760 m within one point): `Scene::processLogics` 58.7 %, of which `AbstractEntity::processLogics` 41.2 %; `Scene::publishStateForRendering` 31.3 %. By function:
`MultipleVisuals::publishStateForRendering` 21.7 %, the mutexes 16.5 %, `MultipleVisuals::shouldBeRemoved` 12.3 %.

Cycles longer than 16 ms reported by the log over the launch: 2002, median 17.3 ms.

## Observations

- The rendering thread is not full here; the same work takes 17 to 20 ms per image on the i7-13850HX (`2026-12-25-rtx-3500-ada-imposter-lit-after-the-filter-validation`), where it does.
- **Close to half of the rendering thread rebuilds the lists** of a scene where nothing moved.
- **The logic thread is full for the same reason**: it visits and publishes again every static entity at every cycle.
- ⚠️ **Past the budget the world runs slow, not only the machine**: `Core::logicsTask()` runs its missed cycles back up to a debt of four cycles, then gives the time up. A cycle always over 16.7 ms is a world in
  slow motion (read in the code; about 34 cycles per second were counted on the i7-13850HX the same day).
- Each lit batch is drawn twice in a row, ambient then sun: two pipelines that alternate, and every change of pipeline binds the descriptor sets again. How much of the driver's share that is was not separated.

## References

- Items `render-lists-rebuilt-every-frame-cpu-cost`, `scene-publication-republishes-every-entity-at-every-cycle`, `mrt-single-pass-deferred` (the sun in the resolve: one draw per batch), `far-shadows-frame-pace-on-windows`.
- `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile` (10 000 balls).
