---
id: 2026-12-26-apple-m6-overlapping-explosions-corrected
title: The overlapping explosions corrected on Apple M6, their cost, and a stall at the first one of a scene without fire
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "'Apple M6', driver 'MoltenVK' (1.4.2), Vulkan 1.3.357"
build: Release
heads:
  projet-alpha: main@ce23f51c
  projet-alpha.data: main@d4ec38c
  emeraude-engine: develop@1f96b84f
  emeraude-base: develop@1dc471f
idle: true (load average 1.1 to 1.4 before each launch, a terminal at about 10 % of a core)
supersedes: [2026-12-26-apple-m6-volumetric-explosion]
tags: [validation, explosion, volumetric, cost, pipeline-cache]
---

# The overlapping explosions corrected, on Apple M6

## Goal

Are the two picture defects of `2026-12-26-apple-m6-volumetric-explosion.md` gone with engine 1f96b84f, and what does the correction cost there?

## Setup

The script, scenes and launch options of that run (headless 1280 × 720, screen-space lane, `TemporalAA/Enabled` true): **live** and **game** with the
validation layer proven loaded, **cost** without it, `Core/Graphics/GPUProfiler/Enabled` true, five barrels held for 20 s first, two launches.

## Results

- Build: 0 error, 0 warning. 0 `VUID-` in both runs with the layer, exit 0. Live: 17 refusals out of 17 say why, 5 error lines, all provoked. Game: 0
  error, 11 explosions as a volume, 22 as a sprite, none left after 7 s.
- The three presets side by side at 1000 ms: no straight line across the smoke, no hard outline. Mean difference with the RTX 3070 Ti: 1.10 levels of
  255; 0.6 to 1.1 over the 13 pictures.
- Cost of `VolumetricMediaEffect`, milliseconds, median [least - most]; "before" is the median of the two launches of the earlier run:

| Explosion held at an age | Launch 1 | Launch 2 | Before |
|---|---|---|---|
| Barrel, radius 4 m, at 15 m, 60 ms | 2.93 [2.44 - 3.06] | 2.91 [2.51 - 2.99] | 2.92 / 2.94 |
| The same, 200 ms | 2.61 [2.34 - 3.24] | 2.46 [2.12 - 2.97] | 2.56 / 2.62 |
| The same, 450 ms | 2.88 [2.59 - 3.32] | 2.82 [2.60 - 3.34] | 2.87 / 2.83 |
| The same, 1000 ms | 4.53 [4.08 - 5.27] | 4.46 [3.97 - 5.11] | 3.83 / 3.89 |
| Missile, radius 12 m, at 40 m, 200 ms | 1.62 [1.14 - 2.31] | 1.70 [1.03 - 2.35] | 1.81 / 1.72 |
| The same, 1000 ms | 4.07 [2.62 - 4.62] | 4.03 [2.44 - 4.58] | 3.99 / 4.00 |
| Grenade, radius 2 m, at 6 m, 200 ms | 3.72 [3.40 - 4.10] | 3.67 [3.32 - 4.12] | 3.72 / 3.77 |
| The same, 1000 ms | 3.46 [2.25 - 4.04] | 3.44 [1.78 - 4.00] | 3.52 / 3.47 |
| Five barrels at 20 m, 200 ms | 15.00 [12.48 - 16.45] | 14.93 [11.83 - 15.98] | 15.08 / 15.32 |
| The same, 450 ms | 6.58 [5.97 - 7.30] | 6.62 [5.71 - 7.32] | 17.09 / 17.09 |
| The same, 1000 ms | 8.94 [8.27 - 9.65] | 8.86 [7.98 - 9.82] | 14.74 / 14.59 |

- **A stall at the first explosion of `physics-debug`**, first launch of this build (its shaders were in no cache), layer on. After the first `detonate`:
  `Slow pipeline creation: an unlabelled pipeline took 253 ms on thread … (a pipeline cache MISS)`, then 192, 298 and 263 ms on the same thread, then
  `logicsTask : 1089.62 ms`. The three launches after it have no such line.

## Observations

- ⚠️ The stall is the one of a scene which announced nothing (graphics doc 50, *Getting ready*): `physics-debug` calls no `Scene::expectCombustion()`. In
  `game-logic`, which announces, the four pipelines were built during the load. Seen once; the frame times were not measured, nor without the layer.
- Five barrels: no gain at 200 ms, 2.6 times cheaper at 450, 1.65 times at 1000. One barrel at 1000 ms costs 16 % more, in both launches.
- Squares of 2 to 3 pixels, a little lighter than the fire around them, at fixed places of a statue behind it; two of the three are its very bright dots,
  there without any explosion. The dark ones of the earlier run did not show, but the explosion was another one: not a proof.
- A regular dotted pattern on the edges of the jets in the flash, in this build, in the one before and in the pictures of the RTX 3070 Ti: neither this
  machine's nor the correction's.
- Eight logic cycles of 40 to 45 ms at the `BlastVolume` commands with the layer, as in the earlier run.
- Not run: the base suite (unchanged), the frame times of the first explosion, Debug.

## References

- Graphics doc 50, *Two explosions which overlap*; item `fire-and-explosion-volumes`; `2026-12-26-apple-m6-volumetric-explosion.md`.
