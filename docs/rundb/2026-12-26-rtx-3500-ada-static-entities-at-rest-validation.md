---
id: 2026-12-26-rtx-3500-ada-static-entities-at-rest-validation
title: The static entities at rest on Windows - build, scenes, the logic back at 60 cycles per second
date: 2026-12-26
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD, not selected)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release (the measurement); Release and Debug (the scenes)
heads:
  projet-alpha: main@46adbd9
  emeraude-engine: after = develop@b5b12a2e; before = develop@3eba8e3f
  emeraude-base: develop@aa9b811
idle: true (CPU and GPU at 0 to 3 % before each launch; one reading of 16 % of CPU before the windows of "before 2", its numbers match "before 1")
supersedes: []
tags: [validation, scenes, logic-thread, render-thread, performance]
---

# The static entities at rest on Windows

## Goal

Is the slow motion of `terrain` on this machine gone once a static entity with nothing to do is at rest (scenes doc 29), and does anything stay frozen.

## Setup

- Scenes: `--window-less`, ray-traced lane, `VK_LAYER_KHRONOS_validation` proven loaded, no audio.
- Measurement: `terrain`, no layer, `--window-less`, 460 m, camera still, perceptual quality factor held at 1. Launches in the order before, after, before, after; two windows of 6 s per launch.
- Logic cycles per second: the node physics recorder of the console on one node, in a separate window of 6 s.

## Results

Builds (MSVC 14.44): Release and Debug 0 error, 0 warning. cppcheck 0 on the 11 engine TUs; clang-tidy 0 in the engine.

| Launch | Images/s | Logic thread, % of a core | Rendering thread | Cycles over budget (median, ms) | Logic cycles/s |
|---|---|---|---|---|---|
| before 1 | 51.2, 50.8 | 98.4, 99.2 | 98.9, 98.2 | 180, 179 (33.4, 33.2) | 29.99 |
| after 1 | 59.1, 59.9 | 2.1, 3.4 | 97.7, 97.1 | 0, 0 | 60.08 |
| before 2 | 50.8, 50.8 | 98.4, 98.2 | 98.2, 99.0 | 179, 179 (33.2, 33.3) | 29.95 |
| after 2 | 61.9, 62.8 | 2.6, 2.1 | 97.4, 96.3 | 0, 0 | 59.94 |

GPU at 2430 MHz, 71 to 78 °C.

Static entities, total / active: Release `terrain` 14002/32, `city` 745/501, `labyrinth` 665/548, `game-logic` 132/2, `geometry-loader` 2/1, `asset-loader` 2/1; Debug `game-logic` 156/2, `labyrinth` 665/548,
`paths` 8/8. All nine: 0 `VUID-`, 0 `[Error]`, exit 0, no line `changed without asking for its publication`. `geometry-loader`: each change of geometry or of material shows in the next picture.

Clouds of `terrain` over 30 s: the sky changes by 0.05 on 255 on average, the same in both versions.

## Observations

- **The world ran at half speed here before, at full speed now**: 30 logic cycles per second, then 60.
- **The images per second rise by 16 to 24 %**, unlike on the i9-14900K. The rendering thread stays full (96 to 99 % of a core): its time per image falls from about 19.4 ms to 15.3 to 16.5. Cause not searched.
- "After 2" is 3 images per second above "after 1": two launches do not say why.
- ⚠️ Two pictures of the sea 2 s apart look nearly alike at full speed (mean change 3.4 to 4.5 on 255) and differ more at half speed (5.7 to 9.0): 2 s is close to the period of the swell. It is not a slower sea. Count
  the logic cycles instead.
- Not run: a moving camera, the Intel GPU, the screen-space lane, a pixel comparison with the version of before.

## References

- Scenes doc 29. Runs `2026-12-26-rtx-3070-ti-static-entities-at-rest-again`, `2026-12-26-apple-m6-static-entities-at-rest-validation`, `2026-12-25-rtx-3500-ada-imposter-lit-after-the-filter-validation` (the profile of
  before).
