---
id: 2026-12-27-multi-windows-sun-in-the-deferred-resolve
title: The sun shaded once per pixel from the G-buffer, against its forward passes, on Windows, RTX 3500 Ada and Intel UHD
date: 2026-12-27
kind: ab
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB, on mains"
    os: "Windows 11"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
  - hardware: "The same laptop, its integrated GPU"
    os: "Windows 11"
    driver: "Graphics device: 'Intel(R) RaptorLake-S Mobile Graphics Controller' (Integrated GPU device, vendor 0x8086, device 0xa788), driver 'Intel Corporation' (101.7095), driver version 101.7095, Vulkan 1.4.323."
build: Release (Debug compiled, not run)
heads:
  projet-alpha: main@f0269354
  emeraude-engine: develop@195450cf
  emeraude-base: develop@be18a82
  projet-alpha.data: 4972705
idle: true (CPU 27 % at one instantaneous reading before sponza, then 4, 7 and 1 %; GPU 1 to 2 % before each launch)
supersedes: []
tags: [performance, validation, lighting, deferred, windows, intel]
---

# The sun shaded once per pixel from the G-buffer, on Windows

## Goal

Does the resolve compile under MSVC, draw the same picture and gain on another NVIDIA card and on an integrated GPU?

## Setup

- `--window-less` (1280 x 720), one launch per scene, the path switched live by `Core.RendererService.setDeferredDirectionalLights(0 / 1)`.
- Speed: no layer, no vertical synchronization, no frame limit, the GPU profiler on, quality factor forced to 1; seven pairs, the order reversed at each pair. NVIDIA: ray-traced lane, windows of 1.7 s after 0.7 s. Intel: screen-space lane (the other does not exist there), windows of 4 s after 1.2 s.
- Pictures: validation layer loaded, exposure pinned (f/8, 0.004 s, ISO 100, then ISO 1600), the simulation paused, the launch pose, effects bypassed.

## Speed

RTX 3500 Ada, median (extremes) of seven windows:

| | `sponza` | `terrain` | `city` | `citadel` |
|---|---|---|---|---|
| images per second, forward | 58.4 (57.9 - 58.5) | 55.7 (55.4 - 56.0) | 87.0 (86.4 - 87.2) | 105.0 (104.5 - 105.3) |
| images per second, resolved | 67.8 (65.8 - 68.2) | 64.4 (63.9 - 64.7) | 96.5 (95.9 - 96.7) | 109.5 (107.3 - 110.3) |
| gain | 16.2 % | 15.7 % | 10.9 % | 4.3 % |
| `ScenePass` (ms) | 5.19 → 2.79 | 8.18 → 5.80 | 2.97 → 1.79 | 3.64 → 3.25 |
| `DeferredLights` (ms) | 0.23 → 0.40 | not run → 0.22 | 0.06 → 0.22 | 0.05 → 0.27 |
| `Frame` (ms) | 15.85 → 13.41 | 13.06 → 10.56 | 8.95 → 7.81 | 7.00 → 6.61 |

The 28 pairs go the same way.

Intel integrated GPU, `sponza`: 5.0 (5.0 - 5.1) → 7.0 (6.9 - 7.3) images per second. `Frame` 167.9 → 112.0 ms, `ScenePass` 105.9 → 50.0, `DeferredLights` 5.03 → 13.31. A window holds 20 to 28 images only: the zones say more than the rate.

## Pictures

Raw pictures, pixels out of 921 600 whose largest channel differs by more than 2 / 8 / 32 levels, resolved against forward. The forward picture against itself: 0 in every case.

| | ISO 100 | ISO 1600 | where |
|---|---|---|---|
| `sponza` | 1551 / 775 / 519 | 14 249 / 1051 / 749 | ivy, isolated pixels |
| `city`, both lanes | 340 / 0 / 0 | 1277 / 146 / 0 | a sunlit tower far away |
| `water-world` | 22 041 / 3780 / 464 | 6207 / 1035 / 70 | palms' shadows on the far island |
| `terrain`, `sea=true` | 9778 / 4158 / 139 | 27 334 / 3246 / 307 | leaves, few far slopes in this view |
| `sponza`, Intel | 1521 / 778 / 525 | 14 129 / 1033 / 751 | not looked at, counts only |

0 `VUID-` in every run. On the NVIDIA pictures: no surface turned black, no stripe on a near surface, the sun never goes out.

## Observations

- At ISO 100 the raw pictures of `sponza` and `city` are mostly black (78 % and 93 % of the pixels at 2 levels or less): they test little, hence the second series.
- `sponza`: 329 pixels of the ivy lit by the forward sun are black once resolved (raw, ISO 100), 1 with every effect on.
- `terrain`, ISO 1600: two white glows on the leaves are in the forward picture and not in the resolved one, a bright pixel spread by the bloom by its look; not probed.
- `sponza`, `city` and `terrain` differ less here than on Linux; not explained.
- Not run: Debug, sanitizers, a window, the other scenes on Intel, a moving camera, a high sun on the far slopes, AMD.

## References

- Topic doc `docs/subsystems/graphics/56-deferred-directional-lights.md`, item `mrt-single-pass-deferred`.
- `2026-12-27-rtx-3070-ti-sun-in-the-deferred-resolve`, `2026-12-27-apple-m6-sun-in-the-deferred-resolve`.
