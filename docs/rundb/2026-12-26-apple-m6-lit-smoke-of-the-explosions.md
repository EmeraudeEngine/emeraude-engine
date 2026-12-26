---
id: 2026-12-26-apple-m6-lit-smoke-of-the-explosions
title: The lit smoke of an explosion on Apple M6, function, look and cost
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "'Apple M6', driver 'MoltenVK' (1.4.2), Vulkan 1.3.357"
build: Release
heads:
  projet-alpha: main@3c9886d2
  projet-alpha.data: main@4972705
  emeraude-engine: develop@e0e1ca33
  emeraude-base: develop@1026c92
idle: false (nobody at the machine and nothing else launched; the animated wallpaper of the system and a terminal ran, the GPU read 9 % just before the launch)
supersedes: []
tags: [validation, explosion, smoke, volumetric, lighting, cost]
---

# The lit smoke of an explosion on Apple M6

## Goal
Do the three compute shaders of the grids of light build and run through MoltenVK, is the look the one of the desktop, and what does the effect cost?

## Setup
- `city`, `revenants=0`, `--window-less` (1280 x 720), CEF disabled, screen-space lane (no ray tracing on this machine).
- A script on the remote console, the same one as on the desktop: 13 pictures with the validation layer (barrel by day, barrel beside a street lamp by night, two
  explosions, a missile on a facade, 33 at once); then the cost, a second launch without the layer, GPU profiler on, 20 s of load before the first reading.

## Results
- Build: 0 error, 0 warning. Layer proven inserted: 0 `VUID-`, 0 `[Error]`, exit 0. "13 pictures; 0 wrong".
- Shaders ready 2682 ms after they were asked for (empty pipeline cache, layer on), 399 ms at the second launch (caches filled, no layer).
- Average of the GPU zones, two readings 3 s apart, barrel of 4 m at 15 m:

| | `VolumetricMediaEffect`, ms | its three passes for the light, ms |
|---|---|---|
| day, 130 ms | 2.049, 2.003 | 0.088, 0.088 |
| day, 330 ms | 2.778, 2.755 | 0.113, 0.111 |
| day, 1000 ms | 4.273, 4.283 | 0.113, 0.133 |
| night, 130 ms | 1.973, 1.985 | 0.065, 0.065 |
| night, 330 ms | 2.713, 2.739 | 0.060, 0.064 |
| night, 1000 ms | 4.195, 4.155 | 0.051, 0.056 |

## Observations
- The same shapes and the same light in the smoke as on the desktop. The car and the facades differ: the desktop's reference used the ray-traced lane.
- A fine diagonal hatching in the shaded smoke by night at 1000 ms. The desktop's picture has it at the same place: it is the weave of the march, corrected the
  same evening (run `2026-12-26-rtx-3070-ti-weave-of-the-march`), not yet verified here.
- No "before" for this view on this machine: what the light adds to the reading of the march is not known here.
- Not run: Debug, a window.

## References
- Graphics doc 52; item `fire-and-explosion-volumes`, lot 6; run `2026-12-26-rtx-3070-ti-lit-smoke-of-the-explosions`.
