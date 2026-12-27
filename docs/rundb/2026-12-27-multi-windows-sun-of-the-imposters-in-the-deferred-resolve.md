---
id: 2026-12-27-multi-windows-sun-of-the-imposters-in-the-deferred-resolve
title: The sun of the distant trees resolved from the G-buffer, on Windows, RTX 3500 Ada and Intel UHD
date: 2026-12-27
kind: ab
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB, on mains"
    os: "Windows 11"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (vendor 0x10de, device 0x27bb), driver 621.47, Vulkan 1.4.357"
  - hardware: "The same laptop, its integrated GPU"
    os: "Windows 11"
    driver: "'Intel(R) RaptorLake-S Mobile Graphics Controller' (vendor 0x8086, device 0xa788), driver 101.7095, Vulkan 1.4.323"
build: Release (Debug compiled, not run)
heads:
  projet-alpha: main@21a45ac6
  emeraude-engine: develop@48f0048a, against 90846a59 with projet-alpha 51670d07 (which lack two smoke changes in between too)
  emeraude-base: develop@be18a82
  projet-alpha.data: f10eeb6
idle: true for the timings (one reading of 18 % CPU before the third launch of the new program, its figures agree with the others)
supersedes: []
tags: [performance, validation, imposters, depth, directional-light, windows, intel]
---

# The sun of the distant trees resolved from the G-buffer, on Windows, RTX 3500 Ada and Intel UHD

## Goal

The same as [the Linux run](2026-12-27-rtx-3070-ti-sun-of-the-imposters-in-the-deferred-resolve.md), under MSVC, on another NVIDIA card and on an integrated GPU. And, once the pass is cheap: what sets the pace now?

## Setup

- `terrain`, `--window-less` (1280×720), poses A (0, 460, 0) looking at (700, 150, 700) and B (0, 760, 0) looking at (900, 150, 300). RTX: ray-traced lane; Intel: screen-space lane.
- Speed (RTX): no layer, no limit, temporal anti-aliasing on, the profiler on, clouds on; three launches of each program in the order after, before, before, after, after, before; median of three windows of 1.6 s.
- Pictures: layer loaded, temporal anti-aliasing off, exposure pinned, the scene NOT paused.

## Results

Images per second on the RTX, the median of each launch:

| | launch pose | A | B |
|---|---|---|---|
| before | 65.6, 65.3, 65.8 | 38.0, 38.1, 37.9 | 41.4, 41.6, 40.5 |
| after | 77.2, 76.2, 76.0 | 92.8, 92.8, 89.7 | 103.6, 102.0, 99.6 |
| extremes, before / after | 64.9-66.2 / 73.9-77.6 | 37.5-38.7 / 88.5-93.4 | 40.3-42.5 / 98.9-105.4 |
| gain | ×1.16 | ×2.44 | ×2.46 |
| the new program, forward → resolved, five pairs | 61.0 → 77.2 | 36.6 → 92.8 | 40.2 → 103.6 |
| `ScenePass`, before → after (ms) | 5.5 → 3.1 | 10.4 → 2.2 | 10.3 → 1.8 |
| `DeferredLights`, before → after (ms) | 0.22 → 0.23 | 0.14 → 0.37 | 0.20 → 0.32 |

What sets the pace of the new program:

| | interval | GPU zones | rendering thread | |
|---|---|---|---|---|
| launch pose | 13.15 ms | 12.9 ms (frame 7.9, sun's shadow map 5.0) | 32 % of a core | the GPU |
| A | 11.3 ms | 11.0 ms (5.5 + 5.4) | 94 % | both |
| B | 9.9 ms | 6.6 ms | 98 % | the rendering thread |

Twelve stack samples a pose: the commonest are in `Scene::castShadows()`, the binding and the drawing of the instanced renderables.

Mean level, sun forward → resolved: RTX A 55.09 → 55.35, B 52.68 → 53.94; Intel A 52.56 → 52.80, B 48.70 → 49.87. No hole and no flicker seen in the woods on enlarged parts, on either GPU.

Stability, temporal anti-aliasing on, 16 still images, beyond 8 / beyond 16 levels, before → after, one launch each:

| | A | B | B, outside the water (pixels) |
|---|---|---|---|
| RTX | 0.97 / 0.07 % → 1.10 / 0.10 % | 0.75 / 0.32 % → 0.74 / 0.29 % | 1118 / 95 → 1553 / 158 |
| Intel | 1.24 / 0.11 % → 1.14 / 0.13 % | 0.60 / 0.15 % → 0.84 / 0.36 % | 1292 / 111 → 1989 / 267 |

Release and Debug: 0 error, 0 warning. 0 `VUID-`, 0 `[Error]` on both GPUs. clang-tidy 0 on the changed lines (12 TUs), cppcheck 0 (12 TUs).

## Observations

- Before, the rendering thread already set the pace over the woods (24 to 26 ms of CPU per image): the forward sun cost its draws as much as its pixels.
- **The shadow map of the sun is now half of the GPU time over the woods**, and its recording is what the rendering thread does most.
- A slightly higher shimmer outside the water in three cases out of four, with one launch a side: no noise between two launches was measured, so nothing is concluded.
- On Intel, temporal anti-aliasing on, the near-black pixels (2 or less) go from 1339 to 2258 at A and from 65 to 93 at B between the two programs. Not looked into.
- Not run: the speed on Intel, the flight, the screen-space lane on the RTX, five launches of each program (three).

## References

- Topic doc `docs/subsystems/graphics/56-deferred-directional-lights.md` § The imposters.
