---
id: 2026-12-28-rtx-3500-ada-explosions-reduced-together
title: Several young explosions marched in the reduced pass together, picture and cost, on Windows
date: 2026-12-28
kind: measurement
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@4e871bbd
  emeraude-engine: develop@4d3fce6b
  emeraude-base: develop@cde7bc5
idle: true for the timings (nothing else running)
supersedes: []
tags: [explosion, volumetric, cost, overlap, windows]
---

# Several young explosions marched in the reduced pass together, on Windows

## Goal
Are four young explosions reduced together on Windows, and is the picture right?

## Setup
`physics-debug`, four barrels of 4 m, 6 m apart, at 20 m of the camera, all of them volumes (`Combustion/VolumeCount` 4).
- **Picture**: the camera's exposure pinned (f/8, 1/250 s, ISO 100), held at 100, 200 and 300 ms, in the screen-space lane then in the ray-traced one, the validation layer proven loaded.
- **Cost**: screen-space lane, no layer, no vertical synchronization, no limit of the frame rate, `setPerceptualQualityFactorOverride(1)`; held at 450 ms for 20 s first, 30 readings, the median [least - most]. Two launches.

## Results
Release, 0 error, 0 warning (MSVC). Milliseconds, launch 1 / launch 2:

| | 200 ms | 450 ms |
|---|---|---|
| `Frame` | 4.522 [4.424 - 4.819] / 4.518 [4.361 - 5.014] | 4.758 [4.703 - 5.090] / 4.771 [4.711 - 4.887] |
| `VolumetricMediaEffect` | 1.897 [1.811 - 2.203] / 1.898 [1.763 - 2.288] | 2.361 [2.300 - 2.468] / 2.382 [2.339 - 2.486] |
| `media/reduced` | 1.672 [1.589 - 1.972] / 1.668 [1.540 - 2.060] | 2.129 [2.064 - 2.233] / 2.144 [2.103 - 2.253] |
| `media/full` | 0.226 [0.216 - 0.232] / 0.227 [0.219 - 0.240] | 0.233 [0.224 - 0.241] / 0.233 [0.226 - 0.250] |

The picture in the screen-space lane, beside the one of the RTX 3070 Ti: same shapes, no hard outline, no staircase, no missing piece. The ray-traced lane was looked at as whole pictures only: nothing wrong seen. 0 `VUID-`, 0 `[Error]` in both.

## Observations
The engine of before was not measured on this card: no gain is given.

## References
Graphics doc 50 (*Several explosions at once*); run `2026-12-28-rtx-3070-ti-explosions-reduced-together`.
