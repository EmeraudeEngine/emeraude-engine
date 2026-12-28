---
id: 2026-12-28-rtx-3500-ada-smoke-out-of-the-mirror
title: A smoke of sprites taken out of the screen-space reflections, on Windows
date: 2026-12-28
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@4e871bbd
  emeraude-engine: develop@4d3fce6b
  emeraude-base: develop@cde7bc5
idle: false (pictures alone, no timing)
supersedes: []
tags: [reflections, particles, smoke, screen-space, windows]
---

# A smoke of sprites taken out of the screen-space reflections, on Windows

## Goal
Is the smoke gone from the mirror on Windows, with the fog and without it?

## Setup
`light-and-shadow-debug` with `particles=smoke,mirror-ground=true`, screen-space lane, start pose, one screenshot about 5 s after the load, the validation layer proven loaded; then `PostProcess.disable(Fog)` and one more. Two launches, the second with the synchronization validation.

## Results
- With the fog: no smoke on the reflected box; its visible part, the trunk and the sphere are reflected; the missing part is dark, with a soft border, as on the RTX 3070 Ti.
- Without the fog: no smoke in the mirror, but the border of the missing part is hard and in steps on the bricks, and the hole takes the right side of the reflected trunk, about a fifth of its width. The same in both launches.
- 0 `VUID-`, 0 `SYNC-HAZARD`, 0 `[Error]`.

## Observations
⚠️ The run `2026-12-27-rtx-3070-ti-smoke-out-of-the-mirror` says "The same without the fog": **that is wrong**. Taken again on the RTX 3070 Ti on 2026-12-28 (engine `develop@4d3fce6b`), the picture without the fog has this hard border and this cut trunk too. Without
fog nor haze the light of the sprites is not kept apart, and a hit is given up from one fiftieth of coverage on.

## References
Graphics doc 13-12 § 11; runs `2026-12-27-rtx-3070-ti-smoke-out-of-the-mirror` and `2026-12-28-apple-m6-smoke-out-of-the-mirror`.
