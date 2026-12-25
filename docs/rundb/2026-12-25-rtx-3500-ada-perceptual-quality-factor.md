---
id: 2026-12-25-rtx-3500-ada-perceptual-quality-factor
title: The perceptual quality factor on Windows — builds, console contract, panorama, pictures at 1 and at 0
date: 2026-12-25
kind: validation
machines:
  - hardware: "Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@407e4be3 + the patch of the lot this run verifies (sha256 99868c56…)
  emeraude-engine: develop@2f7cd996 + the patch of the lot this run verifies (sha256 d25de620…)
  emeraude-base: develop@4dd1a6b
idle: true (CPU, RAM and GPU checked before the lot; before the timed series only the GPU, 5 %, and that no build or instance was running)
supersedes: []
tags: [performance, camera, clouds, windows]
---

# The perceptual quality factor on Windows

## Goal

Does the lot build with MSVC, does the factor follow the motion there, what does it bring, and does its lowest level show?

## Setup

`sponza` and `terrain`, screen-space then ray-traced lane, 1280×720, one instance at a time. The same script as on the other platforms. The layer runs are
separate launches. A last series compares the logic cycle with and without the lot: `terrain`, screen-space lane, camera still, factor 1, 60 s per run
after one warm-up, in the order with, without, with, without.

## Results

- Release and Debug from scratch: 0 error, 0 warning. The Debug binary was not run.
- The script: `RESULT: all passed`, four runs out of four. Layer proven loaded on four runs, 0 `VUID-`, exit 0.

| Images per second | Still, 1 | Still, 0 | Panorama held at 1 | Panorama which follows the motion |
|---|---|---|---|---|
| `sponza`, screen space | 99.9, 100.1 | 111.5, 111.6 | 136.5, 137.6 | 151.8, 151.0 |
| `terrain`, screen space | 36.9, 37.6 | 48.2, 47.9 | 29.2, 30.6 | 32.5, 31.8 |
| `sponza`, ray traced | 56.3, 56.5 | 72.3, 72.2 | 77.1, 77.0 | 91.8, 91.8 |
| `terrain`, ray traced | 36.9, 36.9 | 46.6, 46.6 | 28.9, 30.3 | 31.5, 31.6 |

The logic cycle of `terrain` over 16.67 ms, and the images per second at rest:

| Run | Cycles over | Median | Longest | Images per second |
|---|---|---|---|---|
| With the lot, 1 | 2019 | 29.48 ms | 43.52 ms | 37.8 |
| Without, 1 | 2060 | 28.92 ms | 44.44 ms | 27.0 |
| With the lot, 2 | 1996 | 29.85 ms | 41.31 ms | 37.7 |
| Without, 2 | 2026 | 29.43 ms | 41.45 ms | 27.0 |

## Observations

- ⚠️ **The clouds of `terrain` showed the lowest level**, a regular dotted pattern on their edges and inside a small one, as on the Apple M6. The answer of the same
  day (the steps along the view no longer follow the factor) was not run on this machine.
- `sponza` ray traced at 0: the mean colour holds, the indirect light moves locally on capitals, columns and hangings. After a blur of 17 pixels the mean
  difference is 2.43 (99th centile 18) against 1.05 (7) between two pictures at 1; screen space 0.83 (5) against 0.17 (1). Judged on still pictures only.
- The logic cycle is over its limit at nearly every tick with and without the lot: item `scene-publication-republishes-every-entity-at-every-cycle`.
- At rest the lot takes `terrain` from 27.0 to 37.8 images per second. Which part of it does was not isolated.
- The beach of `water-world`, 8 views: no hole between tiles, no black slope along a crest, at 1 and at 0.
- Not run: the Debug binary, the Intel GPU, the windowed mode.

## References

- Graphics topic 47; `2026-12-25-rtx-3070-ti-perceptual-quality-factor`, `2026-12-25-apple-m6-perceptual-quality-factor`.
