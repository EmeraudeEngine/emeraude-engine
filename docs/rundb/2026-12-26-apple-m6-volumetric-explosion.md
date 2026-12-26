---
id: 2026-12-26-apple-m6-volumetric-explosion
title: The volumetric explosion on Apple M6, function, first explosion and cost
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
  emeraude-engine: develop@4fe7c2a7
  emeraude-base: develop@1dc471f
idle: true
supersedes: []
tags: [validation, explosion, volumetric, cost, taa]
---

# The volumetric explosion on Apple M6

## Goal

Does the volumetric explosion (graphics doc 50) build, answer and draw there as on the machine it was written on, does the first one of a launch hold the
frame, and what does it cost?

## Setup

- One script on every machine, sent with the pictures of the RTX 3070 Ti as the reference. It sends console commands and copies the screenshots; headless
  1280 × 720, `TemporalAA/Enabled` true, screen-space lane.
- **Live** (`physics-debug`, validation layer loaded and proven): an explosion held at an age, every live command of `BlastVolume`, 17
  refusals, then the grenade, the barrel and the missile side by side at 60, 200, 450, 1000 and 1800 ms. 13 pictures.
- **Game** (`game-logic`, `fire=volume`, same layer): the X key twice as a volume, twice as a sprite. 12 pictures.
- **First explosion of a launch** (no layer): `temporalCapture(60, 6, "…keyPress(88, 0)")`, `deltaMS` read in its JSON.
- **Cost** (no layer, `Core/Graphics/GPUProfiler/Enabled` true): five barrels held for 20 s, then the zone `VolumetricMediaEffect`, 30 readings of `last` per
  case, two launches.

## Results

- Build: 0 error, 0 warning. Base suite: 3096 passed, 5 skipped, 6 disabled, 0 failed.
- 0 `VUID-` in both runs with the layer, exit 0 in six launches. Live: 17 refusals out of 17 say why, 5 error lines, all of them provoked. Game: 0 error,
  33 explosions as a volume, 9 as a sprite, none left after 7 s.
- The pictures differ from the reference by 0.8 to 1.5 levels of 255 in 11 of the 13; the first two more, the exposure of the reference was still settling.
- First explosion: longest image 21.1 and 21.4 ms, median 19.5 and 19.7, 16.8 before the key. No pipeline is created at that moment.
- Cost, milliseconds, median [least - most]:

| Explosion held at an age | Launch 1 | Launch 2 |
|---|---|---|
| Barrel, radius 4 m, at 15 m, 60 ms | 2.92 [2.34 - 3.04] | 2.94 [2.53 - 3.11] |
| The same, 200 ms | 2.56 [2.01 - 2.97] | 2.62 [2.23 - 3.02] |
| The same, 450 ms | 2.87 [2.17 - 3.28] | 2.83 [2.30 - 3.49] |
| The same, 1000 ms | 3.83 [3.49 - 4.45] | 3.89 [3.32 - 4.79] |
| Missile, radius 12 m, at 40 m, 200 ms | 1.81 [1.02 - 2.37] | 1.72 [1.15 - 2.40] |
| The same, 1000 ms | 3.99 [2.55 - 4.68] | 4.00 [2.87 - 4.60] |
| Grenade, radius 2 m, at 6 m, 200 ms | 3.72 [3.36 - 4.33] | 3.77 [3.26 - 4.29] |
| The same, 1000 ms | 3.52 [2.21 - 4.12] | 3.47 [2.66 - 3.88] |
| Five barrels at 20 m, 200 ms | 15.08 [13.34 - 16.41] | 15.32 [13.67 - 16.60] |
| The same, 450 ms | 17.09 [16.12 - 17.60] | 17.09 [16.50 - 17.91] |
| The same, 1000 ms | 14.74 [13.79 - 15.89] | 14.59 [13.82 - 16.02] |

## Observations

- **Two defects, the same on the reference pictures** (nobody had seen them there), with the three presets side by side at 1000 ms: a straight horizontal
  edge across the smoke of the missile; the smoke of the barrel cut out of the missile's dust by a hard outline. Both are corrected after this run
  (graphics doc 50, *Two explosions which overlap* and the ring of dust); the correction was not run on this machine.
- ⚠️ Five barrels which overlap take a whole image at 60 Hz on this machine.
- Small dark squares of 2 to 3 pixels in the flash, in one picture: objects of the scene seen through it is the likely reading, not proven.
- With the layer, eight logic cycles of 40 to 47 ms, each just after a `BlastVolume` command; without it a single one of 18.7 ms, at a
  `detonate`. The layer and the commands were not separated.
- A zone the frame no longer records keeps its last value in `getGPUTimings()`: 30 identical readings once nothing burned.

## References

- Graphics doc 50; item `fire-and-explosion-volumes`; `2026-12-26-rtx-3500-ada-volumetric-explosion.md`.
