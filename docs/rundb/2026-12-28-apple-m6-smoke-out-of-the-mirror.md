---
id: 2026-12-28-apple-m6-smoke-out-of-the-mirror
title: A smoke of sprites taken out of the screen-space reflections, Apple M6
date: 2026-12-28
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@4e871bbd
  emeraude-engine: develop@4d3fce6b
  emeraude-base: develop@cde7bc5
idle: true
supersedes: []
tags: [reflections, particles, smoke, screen-space]
---

# A smoke of sprites taken out of the screen-space reflections, Apple M6

## Goal
Is the smoke gone from the mirror on macOS, with the fog and without it?

## Setup
Release, 0 error, 0 warning. `light-and-shadow-debug` with `particles=smoke,mirror-ground=true`, screen-space lane, start pose, one screenshot 5.4 s after the load, the validation layer proven loaded; then `PostProcess.disable(Fog)` and one more. One launch with the synchronization validation.

## Results
- With the fog, two launches: no smoke on the reflected box; the visible part of the box, the trunk and the sphere are reflected; behind the smoke the reflection is missing, dark, with a soft border, as on the RTX 3070 Ti.
- Without the fog, looked at in one launch: no smoke in the mirror. The border of the missing part is sharper: a thin dark band between the smoke and the reflected bricks.
- 0 `VUID-`, 0 `SYNC-HAZARD`, 0 `[Error]`, exit 0.

## Observations
Without fog nor haze the light of the sprites is not kept apart, so a hit is given up as soon as a smoke covers it instead of being weighted: the sharper border comes from there.

## References
Graphics doc 13-12 § 11; run `2026-12-27-rtx-3070-ti-smoke-out-of-the-mirror`. The cost was not measured.
