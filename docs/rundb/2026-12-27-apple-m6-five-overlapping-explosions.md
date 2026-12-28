---
id: 2026-12-27-apple-m6-five-overlapping-explosions
title: Five overlapping explosions by how many stay volumes, Apple M6
date: 2026-12-27
kind: measurement
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@93640271
  emeraude-engine: develop@ac66b091
  emeraude-base: develop@cde7bc5
idle: true (load average 1.47 before the first launch, 1.27 after the last; the GPU at 0 % on 12 readings in a row just before, one reading of 61 % earlier, unexplained)
supersedes: []
tags: [explosion, volumetric, cost, overlap]
---

# Five overlapping explosions by how many stay volumes, Apple M6

## Goal
What do five explosions which overlap cost since the light version of the explosions exists, and is a default of four volumes affordable?

## Setup
- One script on both machines: `physics-debug`, `--window-less` (1280 × 720), no layer, no sound, no CEF, a settings copy: screen-space lane, `TemporalAA/Enabled` true, the GPU profiler on, no vertical synchronization, no limit of the frame rate,
  `Core/Graphics/PostProcessing/Combustion/VolumeCount` at 32 (every explosion a volume), 4 (the default of a high-quality build), 2 (the other default), 0 (the films alone). One launch at a time, in the order 32, 4, 2, 4, 2, 0.
- Five barrels of 4 m of radius, 6 m apart, at 20 m of the camera: the case of `2026-12-26-apple-m6-overlapping-explosions-corrected`. Held at 450 ms for 20 s first, then at each age; 30 readings of `last` per case, the median [least - most].

## Results
Six launches, exit 0, 0 `[Error]`. Milliseconds; two values are the two launches.

| `Frame` | 32 | 4 | 2 | 0 |
|---|---|---|---|---|
| Nothing burns | 6.35 | 6.32 / 6.37 | 6.30 / 6.33 | 6.32 |
| 200 ms | 23.87 | **21.18 / 21.28** | **15.53 / 15.59** | 9.18 |
| 450 ms | 14.27 | 12.83 / 12.97 | 10.89 / 11.03 | 8.17 |
| 1000 ms | 15.76 | 14.21 / 14.34 | 11.39 / 11.51 | 8.13 |

| `VolumetricMediaEffect` | 32 | 4 | 2 | 0 |
|---|---|---|---|---|
| 200 ms | 14.45 [12.39 - 16.39] | 12.50 / 12.64 | 7.09 / 7.15 | 0.73 |
| 450 ms | 6.42 [4.43 - 7.47] | 5.28 / 5.39 | 3.49 / 3.49 | 0.89 |
| 1000 ms | 8.36 [7.53 - 9.69] | 7.01 / 7.12 | 4.18 / 4.32 | 0.99 |

At 200 ms the time is in the pass of every pixel: `media/full` 11.11 / 11.23 with 4 volumes, 5.81 / 5.94 with 2. At 450 and 1000 ms it is in the reduced pass (4.78 to 6.63 with 4), `media/full` at 0.3.

## Observations
- At 200 ms the default of 4 does not hold 60 images a second (16.7 ms), in a scene which costs 6.3 ms without fire; 2 holds it, with 1.1 ms left.
- At 200 ms the balls are still small: their billows span too few pixels for the reduced pass, and each one is marched at every pixel. The dearest moment is the smallest one on screen.
- `Frame` less `VolumetricMediaEffect` grows with the explosions: 6.3 ms without fire, 8.4 to 9.4 at 200 ms, 7.1 to 7.9 later, the films alone included. The zones were not listed there; on the RTX 3070 Ti it is the light the
  explosions cast (`2026-12-27-rtx-3070-ti-five-overlapping-explosions`).
- `media/reduced` reads 5.38 [5.38 - 5.38] with 32 at 200 ms: the last value of a pass which no longer runs, not a cost.
- `media/smoke` moved in one launch only (0.12, up to 0.63).

## References
Graphics docs 49 (*The reduced pass*), 50 and 55; item `fire-and-explosion-volumes`; run `2026-12-26-apple-m6-overlapping-explosions-corrected` (five volumes: 15.0, 6.6 and 8.9 ms).
