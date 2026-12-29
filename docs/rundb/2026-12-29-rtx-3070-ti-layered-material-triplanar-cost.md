---
id: 2026-12-29-rtx-3070-ti-layered-material-triplanar-cost
title: The cost of a triplanar layer on the terrain's rock
date: 2026-12-29
kind: ab
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, GPU NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@07aee930
  emeraude-engine: develop@fea3c085
  emeraude-base: develop@eed2a2b
  projet-alpha.data: main@e3df506 (the triplanar side; the other side is the same file with its two rock layers back on the coordinates, in the working tree for its launches)
idle: true   # a desktop with a browser open (about 20 % of one core), no build, no gate, no other instance; load average 0.8 before and 1.4 after; the GPU read 30 % once before the series and 1 % after it, 3.2 GB of video memory held by the desktop
supersedes: []
tags: [ab, cost, layered-material, triplanar, terrain, gpu-timings]
---

# The cost of a triplanar layer on the terrain's rock

## Goal

What does reading the rock of the testbed's terrain on the three planes of the world cost, against reading it on
the coordinates of the heightfield? The first run of the lot
(`2026-12-29-rtx-3070-ti-layered-material-triplanar`) had left it unmeasured, the machine not being quiet.

## Setup

One binary. The testbed's `terrain` with `day-duration=100000,start-phase=25,forest=false`, window-less
(1280 x 720), the ray-traced lane, WITHOUT the validation layer, the GPU profiler on in a settings copy. Two
sides which differ by the two rock layers of the ground's file only: `"Repeat": 0.5, "FarRepeat": 0.1` (on the
coordinates) against `"Projection": "Triplanar", "TileMetres": 16, "FarTileMetres": 80` (the same sizes). Three
launches of each side, alternated. Per pose: 6 s of rest, the GPU timings cleared, three windows of 8 s (frames
rendered over the wall clock), then the averages of the passes.

Poses (free fly): "mid" 200 m up over 1 km of relief; "down" 20 m up, straight down on grass (no rock in the view:
the control); "wall45" and "wall15" 45 m and 15 m from a rock face of 58 degrees which fills the view; "summit"
from 100 m above that face over the rocky heights.

## Results

Median of the three launches (the three values in brackets):

| Pose | Frames per second, coordinates | Triplanar | Scene pass on the GPU, coordinates | Triplanar |
|---|---|---|---|---|
| mid | 140.2 (140.0, 142.6, 140.2) | 138.4 (138.8, 138.4, 136.3), -1.3 % | 1.98 ms (2.02, 1.97, 1.98) | 2.19 ms (2.18, 2.28, 2.19), +0.21 |
| down (control) | 167.2 (165.2, 169.1, 167.2) | 168.7 (169.4, 168.7, 167.9), inside the spread | 0.64 ms (0.64, 0.62, 0.64) | 0.65 ms (0.63, 0.65, 0.66), inside the spread |
| wall45 | 135.9 (135.9, 136.8, 134.5) | 131.9 (132.6, 130.3, 131.9), -2.9 % | 1.47 ms (1.46, 1.47, 1.48) | 1.75 ms (1.73, 1.75, 1.75), +0.28 |
| wall15 | 137.1 (137.1, 137.1, 135.2) | 135.2 (135.2, 134.6, 135.2), -1.4 % | 1.28 ms (1.30, 1.26, 1.28) | 1.47 ms (1.43, 1.48, 1.47), +0.19 |
| summit | 147.0 (145.5, 147.6, 147.0) | 142.1 (142.1, 141.0, 142.1), -3.3 % | 1.43 ms (1.47, 1.42, 1.43) | 1.72 ms (1.72, 1.74, 1.71), +0.30 |

Every launch: exit 0, 0 `[Error]`, the journal closed.

## Observations

- **+0.2 to +0.3 ms of scene pass where rock fills a 1280 x 720 view**, 13 to 21 % of that pass, 1.3 to 3.3 % of
  the frame rate; outside the spread of the launches at the four poses with rock, inside it where no rock shows.
  A layer on the coordinates costs nothing more: the choice is per layer.
- The face seen from 15 m costs less than from 45 m: close, most of the view faces one axis (one plane read);
  further, the view holds more ground between two planes.
- The scene pass scales with the pixels drawn: about four times these milliseconds are to be expected at
  2560 x 1440. Not measured at that size.
- The frame rates are lower than those of the earlier runs of the same demo (`...-noise-and-far-scale`: 168 at
  "mid"): the file has seven layers and two painted masks since, and this view holds the drainage; the two sides
  of THIS run are the comparison.

## Not run

Another view size; the forward lane; the unified-memory device and the Windows devices (the peers' rounds measured
no frame rate).

## References

- `docs/subsystems/graphics/63-layered-materials.md` § Cost; the item `multi-layer-splat-material`.
