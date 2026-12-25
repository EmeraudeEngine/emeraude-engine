---
id: 2026-12-25-rtx-3070-ti-imposter-light-against-mesh
title: The light of the octahedral imposters against the meshes they replace, and the level they are baked from
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@407e4be3 (reference); main@407e4be3 + the working tree of the same lot
  emeraude-engine: develop@d23e3f59 (reference); develop@2f7cd996 + the working tree of the relief and perceptual quality factor lot
  emeraude-base: develop@4dd1a6b
idle: true
supersedes: []
tags: [vegetation, lod, imposter]
---

# The light of the octahedral imposters against the meshes they replace

## Goal

Which level of detail the imposters must be baked from once the view goes through every level a tree holds, and whether a forest of
imposters looks like the same forest of meshes.

## Setup

`terrain`, `--demo-options day-duration=100000,start-phase=25` with `imposters=true` then `imposters=false`, `--window-less` (1280×720), ray-traced
lane, exposure pinned at f/16, 1/125 s, ISO 100, the perceptual quality factor pinned at 1 where it exists. Two poses above the start point,
altitudes (world Y) 460 m and 760 m. One launch per case, the wind blowing.

## Results

Mean 8-bit level of the horizontal band 30-45 % of the picture, all pixels (red, green, blue), from 460 m:

| Case | Level |
|---|---|
| Imposters baked from the last level the VIEW reaches (levels 5 and 6) | 54.0, 63.5, 37.0 |
| Imposters baked from the last level of the setting's ladder (level 3) | 55.3, 65.5, 38.2 |
| Meshes at every distance | 107.5, 126.5, 88.9 |

Light of the imposters over that of the meshes (linear, mean of the pixels green in the four pictures compared):

| Band, from the top | 460 m, reference | 460 m, the lot | 760 m, reference | 760 m, the lot |
|---|---|---|---|---|
| 30-45 % | 0.14 | 0.16 | 0.08 | 0.09 |
| 45-60 % | 0.49 | 0.54 | 0.13 | 0.15 |
| 60-80 % | 0.62 | 0.66 | 0.35 | 0.40 |
| 80-100 % | 0.75 | 0.78 | 0.45 | 0.51 |

The imposters of the lot, baked from level 3, have the levels of the reference within 1.6 / 255 in every band (45.4 against 45.4 in the farthest one).

## Observations

- The bake keeps the last level of the setting's ladder: `Toolkit::bakeTreeImposter()`.
- The gap between imposters and meshes is older than the lot and grows with the distance. Which side is wrong is not established.
- The ratios of the lot are slightly higher because its MESHES are darker by 0 to 7.5 % (levels 116.9 to 108.5 in the farthest band): they go through
  coarser levels with the distance.

## References

- Item `imposter-lighting-validation-against-mesh`; graphics topics 24-15e and 47.
