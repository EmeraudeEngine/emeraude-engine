---
id: 2026-12-26-rtx-3070-ti-weave-of-the-march
title: The weave of the march in the smoke, four, nine and sixteen reduced rays read back, RTX 3070 Ti
date: 2026-12-26
kind: ab
machines:
  - hardware: "Desktop, Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (+ Intel UHD 770)"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA GeForce RTX 3070 Ti', driver 'NVIDIA' (620.70.10), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: develop@e0e1ca33 ("before"), the same with the working tree of the correction ("after")
  emeraude-base: develop@1026c92
idle: false (the desktop's applications open; load 0.83, GPU at 2 % before the times: an order of magnitude)
supersedes: []
tags: [explosion, smoke, volumetric, dither, ab]
---

# The weave of the march in the smoke

## Goal
Where does the regular pattern of dots in the smoke and the dust come from, and which reading of the reduced image takes it away at the least blur and cost?

## Setup
- `city`, `revenants=0`, `--window-less` (1280 x 720), `--disable-cef --disable-audio`, a settings copy, temporal anti-aliasing OFF for the error, ON for the last pictures.
- Clock and exposure as in run `2026-12-26-rtx-3070-ti-lit-smoke-of-the-explosions`. Barrels of 4 m held at an age: by day at 24, 0.5, -20; by night at 21.5, 0.5, -15.
- Reference: the build of before, 512 steps instead of 192 and `BlastStepRadii` 1 instead of 8, 21 times as many steps across the ball.
- Error: the mean of the three channels minus the reference's, in a box around the explosion, split by scale with Gaussian blurs of 1, 2, 4 and 8 pixels.

## Results
Standard deviation of the error under one pixel, out of 255:

| | 4 rays (before) | 4 rays, march by slices | 9 rays (kept) | 16 rays |
|---|---|---|---|---|
| day, 130 ms (full resolution) | 0.95 | 0.84 | 0.95 | 0.95 |
| day, 570 ms | 0.82 | 0.79 | 0.81 | 0.85 |
| day, 1000 ms | 0.64 | 0.62 | 0.66 | 0.69 |
| night, 570 ms | 1.09 | 1.00 | 0.72 | 0.66 |
| night, 1000 ms | 1.08 | 1.04 | 0.79 | 0.71 |
| night, 1600 ms | 1.13 | 1.16 | 0.89 | 0.82 |

GPU zone `VolumetricMediaEffect` by day, 15 m, median of 12 readings (least to greatest), ms:

| | 330 ms | 570 ms | 1000 ms |
|---|---|---|---|
| before | 1.322 (1.275-1.481) | 1.530 (1.492-1.785) | 1.828 (1.782-1.964) |
| after | 1.341 (1.307-1.432) | 1.464 (1.436-1.626) | 1.770 (1.697-1.821) |

- Validation layer proven loaded, 0 `VUID-`: explosions on the ray-traced and the screen-space lanes, 13 pictures by day and by night, `game-logic` (the wood fire).

## Observations
- By day the number does not move while the dots are gone to the eye: what remains there is the blur of the reduced resolution, not the pattern.
- No cost to be seen: the ranges overlap. One launch of each.
- At 130 ms the explosion is marched at full resolution: a weave of one pixel stays on the edges of its jets, seen only enlarged.
- With the temporal anti-aliasing the pattern became a diagonal hatching, seen on two machines at the same place; it is gone too.
- The wood fire: compared by eye only, the two pictures are not of the same instant.

## References
- Graphics doc 52 § The weave of the march; item `fire-and-explosion-volumes`, lot 6.
