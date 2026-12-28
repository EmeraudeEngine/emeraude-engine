---
id: 2026-12-28-apple-m6-explosions-reduced-together
title: Several young explosions marched in the reduced pass together, picture and cost, Apple M6
date: 2026-12-28
kind: measurement
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@4e871bbd
  emeraude-engine: develop@4d3fce6b
  emeraude-base: develop@cde7bc5
idle: true (load average 1.50 before, 1.07 after; one reading of the GPU at 59 % just before the first launch, not repeated, its source unknown)
supersedes: [2026-12-27-apple-m6-five-overlapping-explosions]
tags: [explosion, volumetric, cost, overlap]
---

# Several young explosions marched in the reduced pass together, Apple M6

## Goal
Does the default of four volumes hold 60 images a second (16.7 ms) at the dearest moment of five explosions, and is the picture right?

## Setup
- **Cost**: the script and the scene of the run this one replaces (five barrels of 4 m, 6 m apart, at 20 m, `physics-debug`, `--window-less`, 1280 × 720, screen-space lane, no layer), `Combustion/VolumeCount` 4. Three launches, 30 readings per case.
- **Picture**: four barrels at the same place, all of them volumes, the camera's exposure pinned (f/8, 1/250 s, ISO 100), held at 100, 200 and 300 ms, the validation layer proven loaded.

## Results
Median of each launch, milliseconds; "before" is the run this one replaces (engine `develop@ac66b091`):

| | `Frame`, before | `Frame` | `VolumetricMediaEffect`, before | `VolumetricMediaEffect` | `media/full` | `media/reduced` |
|---|---|---|---|---|---|---|
| Nothing burns | 6.32 / 6.37 | 7.17 / 7.12 / 7.15 | | | | |
| 200 ms | 21.18 / 21.28 | **13.88 / 13.94 / 14.00** | 12.50 / 12.64 | 4.33 / 4.38 / 4.43 | 0.33 / 0.33 / 0.34 | 3.91 / 3.91 / 3.98 |
| 450 ms | 12.83 / 12.97 | 13.69 / 13.83 / 13.66 | 5.28 / 5.39 | 5.29 / 5.55 / 5.43 | 0.34 / 0.34 / 0.34 | 4.78 / 4.88 / 4.90 |
| 1000 ms | 14.21 / 14.34 | 15.00 / 14.97 / 15.11 | 7.01 / 7.12 | 7.07 / 7.01 / 6.98 | 0.33 / 0.33 / 0.33 | 6.55 / 6.41 / 6.34 |

Greatest reading of `Frame` of the three launches: 15.77 at 200 ms, 15.09 at 450 ms, 16.37 at 1000 ms. 0 `VUID-`, 0 `[Error]`, exit 0 everywhere. In the picture: no hard outline, no staircase, no missing piece.

## Observations
- 16.7 ms are held at every age, the greatest reading included; the dearest age is now 1000 ms.
- Everything outside the media costs about 0.8 ms more than in the run before, with nothing burning too. The reversed depth of the views came in between (engine `fea7345e`); it was not isolated in this scene.
- Lone peaks: `media/films` up to 1.51 with nothing burning in two launches, `media/smoke` up to 0.73 in one.

## References
Graphics doc 50 (*Several explosions at once*); item `fire-and-explosion-volumes`; run `2026-12-28-rtx-3070-ti-explosions-reduced-together`.
