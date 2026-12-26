---
id: 2026-12-26-rtx-3500-ada-overlapping-explosions-corrected
title: The overlapping explosions corrected on Windows, RTX 3500 Ada, and their cost
date: 2026-12-26
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 'NVIDIA' (621.47), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@ce23f51c
  projet-alpha.data: main@d4ec38c
  emeraude-engine: develop@1f96b84f
  emeraude-base: develop@1dc471f
idle: true (CPU 1 to 9 % before each launch, no build, no other instance, mains power)
supersedes: [2026-12-26-rtx-3500-ada-volumetric-explosion]
tags: [validation, explosion, volumetric, cost]
---

# The overlapping explosions corrected, on Windows

## Goal

Are the two picture defects of `2026-12-26-rtx-3500-ada-volumetric-explosion.md` gone with engine 1f96b84f, and what does the correction cost there?

## Setup

The script, scenes and launch options of that run (headless 1280 × 720, ray-traced lane, `TemporalAA/Enabled` true, no CEF, no audio): **live** and **game**
with the validation layer proven loaded, **cost** without it, `Core/Graphics/GPUProfiler/Enabled` true, five barrels held for 20 s first, two launches.

## Results

- Build with MSVC 14.44, incremental: 0 error, 0 warning. 0 `VUID-` in both runs with the layer, exit 0. Live: 5 error lines, all provoked. Game: 0 error,
  19 explosions as a volume, 19 as a sprite, none left after 7 s.
- The three presets side by side at 1000 ms. The straight edge is gone: over x 700 to 900, the largest step between two lines is 0.38 level of 255, 1.76
  before. No cut-out outline. Against the RTX 3070 Ti: mean difference 1.35, no pixel off by more than 20.
- First explosion of a launch, `game-logic`, with the layer: longest image 7.59 ms, median 6.53.
- Cost of `VolumetricMediaEffect`, milliseconds, median [least - most]; "before" is the median of the two launches of the earlier run:

| Explosion held at an age | Launch 1 | Launch 2 | Before |
|---|---|---|---|
| Barrel, radius 4 m, at 15 m, 60 ms | 0.90 [0.86 - 0.97] | 0.97 [0.91 - 1.04] | 1.03 / 0.96 |
| The same, 200 ms | 0.76 [0.73 - 0.79] | 0.74 [0.72 - 0.98] | 0.78 / 0.76 |
| The same, 450 ms | 1.04 [1.02 - 1.07] | 1.03 [1.00 - 1.06] | 0.99 / 0.99 |
| The same, 1000 ms | 1.66 [1.62 - 1.89] | 1.67 [1.62 - 1.73] | 1.37 / 1.38 |
| Missile, radius 12 m, at 40 m, 200 ms | 0.58 [0.56 - 0.60] | 0.58 [0.56 - 0.60] | 0.59 / 0.58 |
| The same, 1000 ms | 1.70 [1.68 - 2.06] | 1.70 [1.67 - 1.95] | 1.61 / 1.62 |
| Grenade, radius 2 m, at 6 m, 200 ms | 1.46 [1.44 - 1.50] | 1.45 [1.43 - 1.49] | 1.42 / 1.46 |
| The same, 1000 ms | 1.12 [1.09 - 1.16] | 1.08 [1.04 - 1.42] | 1.11 / 1.12 |
| Five barrels at 20 m, 200 ms | 6.03 [5.91 - 6.47] | 6.06 [5.90 - 6.47] | 5.97 / 6.01 |
| The same, 450 ms | 2.35 [2.29 - 2.44] | 2.32 [2.26 - 2.46] | 6.74 / 6.88 |
| The same, 1000 ms | 2.96 [2.86 - 3.27] | 2.93 [2.87 - 3.37] | 5.33 / 5.32 |

## Observations

- Five barrels: no change at 200 ms, 2.9 times cheaper at 450, 1.8 times at 1000. ⚠️ One barrel at 1000 ms costs 21 % more, in both launches; the
  missile at 1000 ms about 5 %. The cause was not looked for. "Before" was measured half an hour earlier, not in alternation.
- `PostProcess.getStatus` while nothing burns: "nothing for it to draw" is now the first reason given.
- Not run: the base suite (unchanged), Debug, the integrated GPU, the screen-space lane, a window.

## References

- Graphics doc 50, *Two explosions which overlap*; item `fire-and-explosion-volumes`; `2026-12-26-apple-m6-overlapping-explosions-corrected.md`.
