---
id: 2026-12-25-rtx-3070-ti-imposter-light-from-the-spread-of-its-normals
title: The light of the imposters from the spread of their normals, against the meshes
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@407e4be3 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-engine: develop@2f7cd996 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@4dd1a6b
idle: false (no build, no gate and no other test instance during the series; the desktop of the machine was open)
supersedes: [2026-12-25-rtx-3070-ti-imposter-light-against-mesh]
tags: [vegetation, lod, imposter, lighting]
---

# The light of the imposters from the spread of their normals

## Goal

Once a mesh counts the sun once, what is left between a forest of imposters and the same forest of meshes, and where it comes from.

## Setup

`terrain` with its mixed forest, `day-duration=100000,start-phase=25`, `imposters=true` then `false`, `--window-less` (1280×720), ray-traced lane, exposure
pinned at f/16, 1/125 s, ISO 100, the perceptual quality factor held at 1, from the altitude 460 m. One launch per case, the wind blowing. In
each launch: the full picture, the sun switched off, the shadow maps off, the post-processing off, both off.

## Results

Light of the imposters over that of the meshes, linear, on the canopy (the ground between the trees included), full picture:

| Band, from the top | Roughness 0.6 | Roughness 0.7 | Roughness 0.7 and the spread of the normals |
|---|---|---|---|
| 28-36 % (the farthest) | 0.79 | 0.79 | 0.71 |
| 36-45 % | 1.04 | 1.02 | 0.80 |
| 45-52 % | 1.16 | 1.13 | 0.87 |
| 52-60 % | 1.23 | 1.19 | 0.96 |
| 60-70 % | 1.24 | 1.22 | 0.98 |
| 70-85 % (across the switch at 250 m) | 1.24 | 1.22 | 0.97 |

By blocks of 80×50 pixels, both options off, the largest ratio falls from 1.90 to 1.24.

- With the sun off the ratio is 0.96 to 1.05: the gap is the direct light of the sun.
- The ratios of the second column follow `4c / (1 + c)`, `c` the cosine between the directions of the viewer and of the sun: a free search of the
  sun finds it 70 to 78 degrees high (correlation 0.66 to 0.75 over 179 blocks), in a scene set at noon.
- The closed form against a Monte Carlo of 400 000 leaves, 7 spreads, 13 angles: largest error 0.02.

## Observations

- The bright sheet behind the switch at 250 m is gone. What still shows it: no shadow on the ground beyond 250 m (a limit of the demo), and the hue of the
  `Colonized` species, 5 to 15 % redder as an imposter, whose atlas holds bark on 45 % of its covered texels.
- The farthest band is NOT settled: there the meshes count the sun more than once (equal depths, item `reversed-z-depth`), so they are no reference.

## References

- Graphics topic 24-15e § *The light of an imposter*; `2026-12-25-rtx-3070-ti-light-passes-without-a-margin`.
