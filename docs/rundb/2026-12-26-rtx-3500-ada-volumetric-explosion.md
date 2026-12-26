---
id: 2026-12-26-rtx-3500-ada-volumetric-explosion
title: The volumetric explosion on RTX 3500 Ada, function, first explosion and cost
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
  emeraude-engine: develop@4fe7c2a7
  emeraude-base: develop@1dc471f
idle: true
supersedes: []
tags: [validation, explosion, volumetric, cost, taa]
---

# The volumetric explosion on RTX 3500 Ada

## Goal

Does the volumetric explosion (graphics doc 50) build, answer and draw there as on the machine it was written on, does the first one of a launch hold the
frame, and what does it cost?

## Setup

- One script on every machine, sent with the pictures of the RTX 3070 Ti as the reference. It sends console commands and copies the screenshots; headless
  1280 × 720, `TemporalAA/Enabled` true, ray-traced lane.
- **Live** (`physics-debug`, validation layer loaded and proven): an explosion held at an age, every live command of `BlastVolume`, 17
  refusals, then the grenade, the barrel and the missile side by side at 60, 200, 450, 1000 and 1800 ms. 13 pictures.
- **Game** (`game-logic`, `fire=volume`, same layer): the X key twice as a volume, twice as a sprite. 12 pictures.
- **First explosion of a launch** (no layer): `temporalCapture(60, 6, "…keyPress(88, 0)")`, `deltaMS` read in its JSON.
- **Cost** (no layer, `Core/Graphics/GPUProfiler/Enabled` true): five barrels held for 20 s, then the zone `VolumetricMediaEffect`, 30 readings of `last` per
  case, two launches.

## Results

- Build with MSVC 14.44: 0 error, 0 warning. Base suite: 3098 run, 0 failed, 6 of them skipped, 6 disabled.
- 0 `VUID-` in both runs with the layer, exit 0 in six launches. Live: 17 refusals out of 17 say why, 5 error lines, all of them provoked. Game: 0 error,
  31 explosions as a volume, 9 as a sprite, none left after 7 s.
- First explosion: longest image 6.34 and 7.67 ms, median 5.29 and 5.25; the flash shows from image 12 and 13.
- Cost, milliseconds, median [least - most], mains power, GPU at 84 °C after the load:

| Explosion held at an age | Launch 1 | Launch 2 |
|---|---|---|
| Barrel, radius 4 m, at 15 m, 60 ms | 1.03 [0.98 - 1.11] | 0.96 [0.90 - 1.18] |
| The same, 200 ms | 0.78 [0.75 - 0.80] | 0.76 [0.74 - 0.79] |
| The same, 450 ms | 0.99 [0.98 - 1.03] | 0.99 [0.98 - 1.25] |
| The same, 1000 ms | 1.37 [1.34 - 1.65] | 1.38 [1.36 - 1.61] |
| Missile, radius 12 m, at 40 m, 200 ms | 0.59 [0.57 - 0.62] | 0.58 [0.55 - 0.60] |
| The same, 1000 ms | 1.61 [1.59 - 1.66] | 1.62 [1.58 - 1.66] |
| Grenade, radius 2 m, at 6 m, 200 ms | 1.42 [1.39 - 1.44] | 1.46 [1.43 - 1.48] |
| The same, 1000 ms | 1.11 [1.08 - 1.17] | 1.12 [1.10 - 1.38] |
| Five barrels at 20 m, 200 ms | 5.97 [5.87 - 6.27] | 6.01 [5.89 - 6.49] |
| The same, 450 ms | 6.74 [6.60 - 7.02] | 6.88 [6.83 - 7.29] |
| The same, 1000 ms | 5.33 [5.22 - 5.65] | 5.32 [5.26 - 5.66] |

## Observations

- **Two defects, the same on the reference pictures** (nobody had seen them there), with the three presets side by side at 1000 ms: a straight horizontal
  edge across the smoke of the missile; the smoke of the barrel cut out of the missile's dust by a hard outline. Both are corrected after this run
  (graphics doc 50, *Two explosions which overlap* and the ring of dust); the correction was not run on this machine.
- While nothing burns, `PostProcess.getStatus` names the pass as a fallback "ray tracing unavailable or not ready, or no main directional light": the
  reason is wrong, a scene which announced a fire has the pass and nothing to draw.
- A zone the frame no longer records keeps its last value in `getGPUTimings()`: 30 identical readings once nothing burned.
- Not run: Debug, the integrated GPU, the screen-space lane.

## References

- Graphics doc 50; item `fire-and-explosion-volumes`; `2026-12-26-apple-m6-volumetric-explosion.md`.
