---
id: 2026-12-28-rtx-3070-ti-smear-of-what-is-no-polygon
title: What the temporal anti-aliasing keeps of the past in the clouds, the light shafts and the additive sprites, before and after
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@5b3ad03a
  emeraude-engine: develop@0979e034
  emeraude-base: develop@cde7bc5
idle: false for the pictures (light builds and one instance on the integrated GPU beside some of them), true for the timings
supersedes: []
tags: [taa, clouds, volumetric-light, sprites, fog, water]
---

# What the temporal anti-aliasing keeps of the past where there is no polygon

"Before" is the heads above, "after" the same with the change of graphics doc 13-12 § 06, *What is no polygon and moves*, not committed when measured.

## Goal
How much of the past does the picture hold in the clouds, the light shafts and the sprites which add their light, what causes it, and what is left of it after the change?

## Setup
- `--window-less`, 1280 x 720, screen-space lane, 60 images a second, exposure pinned in `forest`, lens flare off, no validation layer.
- The camera moves by a held key (`strafe` 10 m/s, or `turn`), the scene is paused in full motion, then `temporalCapture(24)`, then a screenshot 1.6 s later: the settled picture.
- The value: the greatest gap of the three channels between the first still frame and the settled picture, mean / 255, and the share of the pixels past 8.
- Parked pictures: 16 consecutive frames; the gap from one frame to the next.
- Timings: the GPU profiler, no frame limit, the scene paused, median of 8 readings, two launches of each side, alternated.

## Results

What each culprit weighs, before (the effect switched off in turn):

| Scene | Everything | Without the shafts | Without the TAA |
|---|---|---|---|
| `forest`, strafe, sky (rows 0 to 400) | 4.68 / 12.4 % | 4.73 / 12.5 % | 0.00 |
| `forest`, turn, sky (rows 0 to 420) | 3.62 / 11.6 % | 0.11 / 0.1 % | 1.36 (the mask of the shafts, its own history) |
| `game-logic fire=sprite`, still camera, box of the flame | 17.2 / 39.7 % | - | 0.0 |

Before and after:

| Scene | Before | After |
|---|---|---|
| `forest`, strafe, sky | 4.93 / 12.9 %, max 132 | 0.29 / 0.6 %, max 37 |
| `forest`, turn, sky | 3.83 / 13.0 %, max 31 | 0.08 / 0.00 %, max 37 |
| `forest`, strafe, whole picture | 5.13 / 15.6 % | 2.42 / 8.4 % (foliage and outlines of the trees) |
| `forest`, turn, whole picture | 5.01 / 19.6 % | 0.39 / 0.7 % |
| `game-logic fire=sprite`, still camera, box of the flame | 17.8 / 38.9 % | 2.3 / 4.5 % (one pixel on the edges of the present flame) |
| `game-logic fire=volume`, the same | 2.33 / 5.6 % | 2.45 / 5.8 % (unchanged) |

Parked, from one frame to the next, mean / 255 and share past 4:

| Scene | Before | After |
|---|---|---|
| `forest`, sky | 0.006 | 0.006 |
| `forest`, whole picture | 0.424 / 1.85 % | 0.435 / 2.00 % |
| `light-and-shadow-debug`, facing the sun, no fog | 0.059 / 0.00 % | 0.137 / 0.00 % |
| the same, marched fog | 0.272 / 0.00 % | 0.196 / 0.03 % (1.187 / 3.17 % while the thickness came from the march) |
| the same, closed-form fog | 0.173 / 0.00 % | 0.158 / 0.13 % |

What stands in front of the shafts still attenuates them:

| Scene | Before | After |
|---|---|---|
| `light-and-shadow-debug`, facing the sun, mean of the picture: no fog / marched / closed form | 191.4 / 188.6 / 197.5 | 191.9 / 189.7 / 198.6 |
| `water-world sky=physical`, sun at 62.6 degrees, what the shafts add: above / at the surface / 5 m under | +58.7 / +56.1 / +6.9 | +59.4 / +57.1 / +6.4 |

GPU, milliseconds, launch 1 and launch 2:

| Pass | Before | After |
|---|---|---|
| `forest`, `TAAEffect` | 0.093, 0.093 | 0.115, 0.116 |
| `forest`, `VolumetricLightEffect/internal` | 0.078, 0.077 | 0.078, 0.079 |
| `forest`, `PostFXChain` | 2.110, 2.216 | 2.225, 2.192 |
| `forest`, `Frame` | 8.977, 9.152 | 9.114, 9.123 |
| fog, `TAAEffect` | 0.088, 0.090 | 0.089, 0.090 |
| fog, `PostFXChain` | 2.338, 2.349 | 2.378, 2.383 |
| fog, `Frame` | 4.750, 4.780 | 4.797, 4.825 |

Validation layer loaded, 0 VUID: `water-world sky=physical`, `light-and-shadow-debug cloud=true` with the marched fog and an explosion, `game-logic fire=sprite`, `forest`, `beams`.

## Observations
- Read at the pixel alone, the medium left a grid of dots behind every cloud: its end is a dither.
- Before the change, 1.2 s after the shafts are switched off, 20 to 64 % of the picture still held more than 8 / 255 of them.
- The fires and explosions of sprites of the testbed added their light and wrote their depth: the first version of the correction did nothing on them.
- Without a depth, they showed large coloured squares, and so did `sprite` before the change: the opacity floor of 0.002, meant for the smokes, let through the 1 / 255 of
  alpha of a compressed texture, at 5000 nits.
- Two instances which capture in the same second write the same file: one screenshot was replaced by another instance's.

## References
- Graphics docs 13-12 § 06, § 35 and 57; item `particles-and-translucents-report-no-motion`.
- Not run: macOS, Windows, AMD; a cloud entity which moves by itself; a glass in front of a moving object.
