---
id: 2026-12-27-apple-m6-live-dust-and-lit-smoke
title: The live dust of the filmed explosions, the lit smoke of particles and the 3D bindless array of 64 on macOS
date: 2026-12-27
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@51670d07, its data at f10eeb6
  emeraude-engine: develop@90846a59, then the same with the reduced 3D array at 64 (uncommitted patch)
  emeraude-base: develop@be18a82
idle: true (load average 1.04 to 1.24 before each launch measured)
supersedes: []
tags: [explosion, film, dust, particles, smoke, taa, bindless, macos]
---

# The live dust, the lit smoke and the 3D array, on macOS

## Goal
Is the ring of dust missing in the run `2026-12-27-apple-m6-films-of-the-explosions` there now, does the lit smoke hold on MoltenVK, and does an array of 64 end the defect of `terrain`?

## Setup
- Screen-space lane, `--window-less`, 1280 × 720, `--disable-cef`. `city`: the clock at noon and stopped (sun at 15.9 degrees), exposure pinned.
- Dust: an explosion of 4 m held at 700 ms, `Combustion/VolumeCount` 0 and 32. The ring: ground points 8 to 12 m from the centre, half nearer to the camera, pixels changed by more than 0.01.
- Cost: no layer, no vertical synchronization, no limit, the anti-aliasing off, explosions at x 15 / 21 / 27 / 33 and z −18 / −23, the camera at (24, 5, 0), held at 1100 ms, the median of 16 readings.
- `terrain`: `sea=true,day-duration=100000,start-phase=16`, three launches, one with the layer; once `forest=false` with an explosion of 7 m held at 900 ms.

## Results
- Build: 0 error, 0 warning. The layer loaded: 0 `VUID-`, 0 `[Error]`, exit 0 at every launch.
- **Dust**: a full ring from the three heights, no flat line. Mean linear colour, film / volume: 0.91 from (24, 5, 0), 0.93 from (24, 13, −8), 0.95 from (24, 22, −16). No green or magenta pixel.
- Lit smoke: lit, no black part before the sky. `particles=cutout`: the bands level from one ring to the next.
- **The trail of a missile at noon, anti-aliasing on: thin pale wavy lines, like contour lines, over the walls and the road around the smoke**, in two launches of two; none with the anti-aliasing off.
- `particles=smoke`: brighter before the box than beside it, a sharp edge along the box. `particles=cutout`: dotted pixels inside the rings, faint arcs above the column.
- The table with the patch: `Reduced to 1D[32], 2D[924], 3D[64], Cube[128], CubeArray[32].`; `Clouds ready: 32 of 32` in the three launches, no `[Error]`; the explosion shades the ground.

| `VolumeCount` | Explosions | `full` | `reduced` | `reflected` | Sum (extremes) | `Frame` |
|---|---|---|---|---|---|---|
| 0 | 0 | none | none | none | 0 | 13.84 |
| 0 | 1 | 0.22 | 0.35 | 0.17 | 0.73 (0.70–0.76) | 14.58 |
| 0 | 8 | 0.31 | 1.91 | 0.46 | 2.68 (2.62–2.73) | 17.25 |
| 4 | 1 | 0.24 | 2.35 | 0.40 | 3.01 (2.93–3.10) | 17.53 |
| 4 | 8 | 0.35 | 8.52 | 1.20 | 10.04 (9.74–10.41) | 25.67 |

A second launch of 0: 0.75 and 2.65.

## Observations
- The contour lines are a defect of the anti-aliasing's tag, reproduced on an RTX 3070 Ti and corrected the same day: run `2026-12-27-rtx-3070-ti-smoke-in-full-sun`.
- The edge along the box is the fog: item `blended-sprites-take-the-fog-behind-them`. The dots of the rings: a cut-out sprite reports no motion, item `particles-and-translucents-report-no-motion` (not tried with the anti-aliasing off).
- With eight explosions the four volumes of the default cost 7.4 ms more than the films alone.

## References
Graphics docs 06-6, 55, 57. Runs `2026-12-27-apple-m6-films-of-the-explosions`, `2026-12-27-rtx-3500-ada-live-dust-and-lit-smoke`.
