---
id: 2026-12-26-rtx-3500-ada-lit-smoke-of-the-explosions
title: The lit smoke of an explosion and its corrected weave, RTX 3500 Ada on Windows, function, look and cost
date: 2026-12-26
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@3c9886d2
  projet-alpha.data: main@4972705
  emeraude-engine: develop@bc25d498
  emeraude-base: develop@1026c92
idle: true (CPU 2 %, GPU 0 %, 49 C before the cost launch; 84.6 C at the end, its clock not recorded)
supersedes: []
tags: [validation, explosion, smoke, volumetric, lighting, dither, cost]
---

# The lit smoke of an explosion on Windows

## Goal
Do the grids of light build with MSVC and run on Windows, is the look the one of the Linux desktop, is the weave of the march gone, and what does the effect cost?

## Setup
As in run `2026-12-26-apple-m6-lit-smoke-of-the-explosions`: the same script, 13 pictures with the validation layer, then the cost in a launch without it.
Ray-traced lane, temporal anti-aliasing on, 1280 x 720, `--window-less`.

## Results
- Build: MSVC 14.44, 0 error, 0 warning. Layer proven inserted: 0 `VUID-`, 0 `[Error]`, exit 0. "13 pictures; 0 wrong".
- Shaders ready 8353 ms after they were asked for (first launch of this build, layer on), 1668 ms at the second launch.
- Whole pictures against the Linux desktop's, mean absolute difference out of 255: barrel by a lamp by night at 1000 ms 1.77 (2.05 % of the pixels over 8, a traffic light
  has another colour), by day at 1000 ms 0.56 (0.29 %).
- Average of the GPU zones, two readings 3 s apart, barrel of 4 m at 15 m:

| | `VolumetricMediaEffect`, ms | its three passes for the light, ms |
|---|---|---|
| day, 130 ms | 1.435, 1.226 | 0.063, 0.063 |
| day, 330 ms | 1.472, 1.460 | 0.061, 0.062 |
| day, 1000 ms | 2.033, 2.051 | 0.057, 0.058 |
| night, 130 ms | 0.993, 0.989 | 0.063, 0.063 |
| night, 330 ms | 1.263, 1.261 | 0.060, 0.060 |
| night, 1000 ms | 1.773, 1.786 | 0.057, 0.057 |

- By night at 570 ms, the dust nearest the camera (x 230-530, y 580-660) keeps a very faint grid, about 8 pixels across. The Linux desktop has the same one at the
  same place: strongest frequency 0.12 cycle per pixel on both, detail of 1.62 and 1.63 out of 255 rms. Before the correction the desktop had 1.96 there, at 0.19.

## Observations
- No "before" on this machine: the cost of the light alone is not known here.
- The grid of 8 pixels is what nine rays leave of the dither, not a fault of this machine.
- Not run: Debug, the Intel UHD, the screen-space lane, a visible window.

## References
- Graphics doc 52; item `fire-and-explosion-volumes`, lot 6; run `2026-12-26-rtx-3070-ti-weave-of-the-march`.
