---
id: 2026-12-27-rtx-3500-ada-smoke-of-sprites-in-the-fog
title: A smoke of particles takes the fog at its own distance, on Windows
date: 2026-12-27
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (vendor 0x10de, device 0x27bb), driver 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@e139d5fc before, main@d4318399 after, its data at f10eeb6
  emeraude-engine: develop@363d9b72 before, develop@fffb4414 after
  emeraude-base: develop@be18a82
idle: true for the cost (GPU 0 to 3 % before each launch, CPU 0 to 12 %, once 34 %)
supersedes: []
tags: [particles, smoke, fog, performance, gpu, windows]
---

# A smoke of particles takes the fog at its own distance, on Windows

## Goal
Is the cut in the smoke gone on Windows with the grid of the air (graphics doc 58), and what does it cost there?

## Setup
1280 × 720, screen-space lane unless said.
- The validation layer, with the anti-aliasing: `light-and-shadow-debug particles=smoke` in both lanes and with the closed form of the fog, `sky-lab`, `city` with a missile fired, `forest`. Three instances at a time.
- The picture: no layer, the pose of the start, 6 s after the camera is there, the anti-aliasing on; the mean of 12 screenshots taken one after the other (not consecutive frames), one series a case.
- The cost: no layer, no vertical synchronization, no limit, the anti-aliasing off, the profiler on; the median of 12 readings, two launches of each, alternated.

## Results
The build: 0 error, 0 warning. The layer loaded in the six launches, 0 `VUID-`, 0 error line.

The step of brightness inside the smoke at the side of the box, the largest of the three channels, in levels of 255:

| | With the fog | Without |
|---|---|---|
| Before | 126.8 | 5.9 |
| After | 8.8 (red 3.1, green 4.2, blue 8.8) | 5.1 (red 1.8, green 2.5, blue 5.1) |

By eye: no edge along the box, the trunk or the horizon, on the mean picture and on single ones.

The cost, milliseconds, the median of each launch:

| Scene | Build | Frame | `ScenePass` | `AirGrid` |
|---|---|---|---|---|
| Smoke in the fog | before | 6.883, 6.909 | 4.558, 4.569 | |
| | after | 6.915, 6.963 | 4.571, 4.585 | 0.055, 0.055 |
| Fog, no smoke | before | 5.341, 5.341 | 3.029, 3.013 | |
| | after | 5.326, 5.356 | 3.008, 3.029 | not recorded |

## Observations
- The 3.7 levels left over the value without fog are inside what the smoke does by itself: the same measure on single pictures goes from 0.4 to 29.
- With the smoke, + 0.04 ms on the frame; the readings of one launch spread over 0.2 to 0.6 ms.
- The cut of a first launch was not caught, one picture a second: the caches of the application were empty, the one of the driver was not.
- `city`: the missile burst close to the camera. The programs ran under the layer; the trail in the fog cannot be judged from those pictures.
- Not run: Debug, the unit tests.

## References
Graphics doc 58. Runs `2026-12-27-rtx-3070-ti-smoke-of-sprites-in-the-fog`, `2026-12-27-rtx-3070-ti-cost-of-the-air-grid`, `2026-12-27-apple-m6-smoke-of-sprites-in-the-fog`.
