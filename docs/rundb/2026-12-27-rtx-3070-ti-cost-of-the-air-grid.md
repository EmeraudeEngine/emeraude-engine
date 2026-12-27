---
id: 2026-12-27-rtx-3070-ti-cost-of-the-air-grid
title: The cost of the grid of the air and of the light of the sprites kept apart
date: 2026-12-27
kind: measurement
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@21a45ac6 before, main@e139d5fc after, its data at f10eeb6
  emeraude-engine: develop@48f0048a before; after, develop@363d9b72 with the grid (uncommitted at the time of the run)
  emeraude-base: develop@be18a82
idle: true (no build, no other instance; the desktop session was open)
supersedes: []
tags: [particles, smoke, fog, performance, gpu]
---

# The cost of the grid of the air

## Goal
What do the grid of doc 58, its reading by each sprite and the seventh attachment cost, with a smoke and without one?

## Setup
Release, `--window-less`, 1280 × 720, screen-space lane, no layer, no vertical synchronization, no limit, the anti-aliasing off, the pose of the start, 6 s after the load. `getGPUTimings()`: the median of 12 readings 0.8 s apart, in milliseconds.
- `light-and-shadow-debug particles=smoke`, the marched fog: before, after, after, before.
- `light-and-shadow-debug` without a smoke, and `forest` (the haze of the sky): before, after.

## Results

| Scene | Build | Frame | `AirGrid` | `ScenePass` | `VolumetricScatteringEffect` | `PostFXChain` |
|---|---|---|---|---|---|---|
| Smoke in the fog | before | 6.563 | | 3.963 | 0.355 | 2.443 |
| | after | 6.694 | 0.057 | 4.040 | 0.358 | 2.469 |
| | after | 6.691 | 0.057 | 4.024 | 0.357 | 2.467 |
| | before | 6.656 | | 4.022 | 0.368 | 2.467 |
| Fog, no smoke | before | 5.157 | | 2.562 | 0.356 | 2.458 |
| | after | 5.198 | not recorded | 2.583 | 0.357 | 2.470 |
| `forest` | before | 9.873 | | 5.495 | | 1.446 |
| | after | 9.338 | not recorded | 5.434 | | 1.337 |

Memory, computed from the formats: the attachment 7.0 MiB at 1280 × 720 and 15.8 MiB at 1920 × 1080, the grid 7.0 MiB at any size. In a scene with fog or haze alone.

## Observations
- With the smoke: + 0.08 ms on the frame (the mean of the two medians of each side), 0.057 of it the grid. The two launches of one build differ by up to 0.09 ms: the rest is inside the noise.
- Without a smoke, + 0.04 ms, inside the noise. The gain read on `forest` is noise too: one launch a side, nothing of the change makes it faster.

## References
Graphics doc 58. Run `2026-12-27-rtx-3070-ti-smoke-of-sprites-in-the-fog`.
