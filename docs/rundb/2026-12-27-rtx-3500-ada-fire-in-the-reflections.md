---
id: 2026-12-27-rtx-3500-ada-fire-in-the-reflections
title: The explosions in the reflections on Windows, their picture on both lanes and their cost, RTX 3500 Ada
date: 2026-12-27
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@f9176aa7
  projet-alpha.data: main@4972705
  emeraude-engine: develop@ca76ba5e
  emeraude-base: develop@097b784
idle: true (GPU at 3 and 4 % before the two launches; processor at 23 % before the one without the reflections, not read before the other)
supersedes: []
tags: [validation, explosion, volumetric, reflections, ray-tracing, cost]
---

# The explosions in the reflections, on RTX 3500 Ada

## Goal
Do the new texts of the shaders compile with MSVC? Is the picture the one of Linux on both lanes, and what does it cost?

## Setup
`--window-less` (1280 x 720), mains power. With the validation layer: `light-and-shadow-debug` (`mirror-ground=true`, a barrel of 1.2 m held at 60, 200 and 400 ms) on the ray-traced then the
screen-space lane; `city` (`revenants=0`, a barrel of 3 m held at 70 ms beside the car), ray-traced lane. Times: ray-traced lane, without the layer, no vertical synchronization, no frame limit,
12 s after each hold, no screenshot in those launches; the median of three reads 2 s apart, one launch per side.

## Results
MSVC 14.44, Release: 0 error, 0 warning. Three runs with the layer loaded: 0 `VUID-`, 0 error line, exit 0. The drawing was ready 0.3 s after it was asked for.

Pictures: the explosion upside down in the floor on both lanes, same shape and colour, soft edges, no dot, no halo; the flash in two of the lower windows of the street.

| Age | `reflected` | `full`, on / off | Frame, on / off |
|---|---|---|---|
| 60 ms | 0.24 | 1.80 / 1.83 | 7.23 / 7.11 |
| 200 ms | 0.28 | 2.31 / 2.35 | 7.79 / 7.62 |
| 400 ms | 0.31 | 2.65 / 2.67 | 8.14 / 7.93 |

## Observations
- One read of `reflected` out of nine gives 0.531 ms (60 ms; the two others 0.239 and 0.242). Not explained.
- Ray-traced lane: the sphere is paler and more blurred in the floor than on the screen-space lane, and the joints of the bricks fainter. Not of this lot: the same view with the build of before it (Linux,
  RTX 3070 Ti) shows the same sphere.
- Black patches with ragged edges on the rear of the car. Not of this lot either: the build of before it shows them (item `rtr-metallic-paint-blotches`).
- Not run: the flame, an explosion in motion, the Intel graphics of the machine.

## References
Graphics doc 53; runs `2026-12-27-rtx-3070-ti-fire-in-the-reflections`, `2026-12-27-apple-m6-fire-in-the-reflections`.
