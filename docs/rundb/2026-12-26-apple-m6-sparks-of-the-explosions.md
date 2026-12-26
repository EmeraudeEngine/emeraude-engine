---
id: 2026-12-26-apple-m6-sparks-of-the-explosions
title: The sparks and the embers of an explosion, pictures and cost, Apple M6
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "MoltenVK 1.4.2, com.apple.AGXG18G 363.5.5"
build: Release
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: develop@a7e7ca1c
  emeraude-base: develop@bff6350
  projet-alpha.data: main@4972705
idle: true (the cost); the pictures are no measurement
supersedes: []
tags: [explosion, sparks, volumetric, validation, cost]
---

# The sparks and the embers of an explosion, on an Apple M6

## Goal
The same pictures as on Linux, no validation error on Metal, and what the sparks cost on a tile-based GPU.

## Setup
- `city`, `revenants=0`, window-less (1280 x 720), a settings copy, screen-space lane, temporal anti-aliasing on.
- Pictures with the validation layer: a barrel of 4 m on the road held at 130, 330, 570, 1000 and 2000 ms, amounts 0 and 4 at 330 ms, a missile of 9 m
  against a facade (200, 500, 1500), a barrel in the air (330, 800), four more of a barrel in motion.
- Cost without the layer, `Core/Graphics/GPUProfiler/Enabled` on: the barrel held at 15 m, 20 s of load first, then the amounts of sparks and embers at 0, 1, 0, 1, 2.5 s each.

## Results
- Build: Release 130/130 and Debug 132/132, 0 error, 0 warning.
- 16 pictures, 11 checks of 11 (amounts, the refusal of 5, the keys of the preset file, a life of 5151 ms, the removal once over). 0 `VUID-`, the layer proven loaded, exit code 0.
- Beside the pictures of the RTX 3070 Ti: the same, each spark at the same place (looked at, four pairs).
- "What draws the flames and the explosions is ready, 1477 ms after it was asked for." (407 ms in the second launch.)

`VolumetricMediaEffect`, milliseconds, last / average:

| Age | 0 | 1 | 0 | 1 |
|---|---|---|---|---|
| 130 ms | 1.778 / 1.958 | 1.887 / 2.027 | 2.134 / 2.019 | 2.098 / 2.012 |
| 330 ms | 2.804 / 2.501 | 2.337 / 2.504 | 2.581 / 2.561 | 2.278 / 2.527 |
| 1000 ms | 3.656 / 3.679 | 4.244 / 3.739 | 4.411 / 3.835 | 4.555 / 3.831 |
| 3500 ms (embers alone) | 0.038 / 0.042 | 0.048 / 0.035 | 0.038 / 0.027 | 0.038 / 0.029 |

## Observations
- The sparks cost less than what separates two readings of the same case: under 0.1 ms on the averages.
- The averages run on from one case to the next (the profiler's own window): a small difference between two amounts would be flattened. The last values say the same.

## References
- `docs/subsystems/graphics/51-the-sparks-of-an-explosion.md`; the Linux run: `2026-12-26-rtx-3070-ti-sparks-of-the-explosions`.
