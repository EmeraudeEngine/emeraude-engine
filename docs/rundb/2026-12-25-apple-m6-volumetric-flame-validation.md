---
id: 2026-12-25-apple-m6-volumetric-flame-validation
title: The volumetric flame on Apple M6 - build, base suite, validation layer, cost, and thin lines across the flame
date: 2026-12-25
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "'Apple M6', driver 'MoltenVK' (1.4.2), Vulkan 1.3.357"
build: Release
heads:
  projet-alpha: main@46adbd9
  emeraude-engine: develop@5ef4099a
  emeraude-base: develop@aa9b811
idle: true (CPU 97.8 % idle before the second launch; the first one started about a minute after the test suite)
supersedes: []
tags: [validation, fire, volumetric, post-process, taa]
---

# The volumetric flame on Apple M6

## Goal

Does the volumetric wood fire build, validate and look right on MoltenVK, and what does it cost there?

## Setup

- `game-logic`, headless 1280 × 720, screen-space lane, the temporal anti-aliasing on.
- Function: `fire=sprite`, the validation layer loaded, six switches between sprite and volume, pictures from 5.5 m and 3 m.
- Cost: `fire=volume`, no layer, `Core/Graphics/GPUProfiler/Enabled` true, two launches, 40 readings of the zone
  `VolumetricMediaEffect` for each pose.

## Results

- Build: 0 error, 0 warning. Base suite: 3101 run, 3096 passed, 5 skipped, 0 failed. 0 `VUID-`, 0 error, exit 0.
- Cost in milliseconds, median [least - most]:

| Pose | Launch 1 | Launch 2 |
|---|---|---|
| Out of view | 0.051 [0.003 - 0.069] | 0.051 [0.010 - 0.065] |
| 5.5 m | 0.693 [0.192 - 1.157] | 0.675 [0.256 - 1.011] |
| 3 m | 1.054 [0.569 - 1.491] | 1.130 [0.542 - 1.600] |
| 1.5 m | 1.823 [0.715 - 2.547] | 1.889 [0.877 - 2.458] |

- The whole frame at 1.5 m: 20.1 ms on average (scene pass 10.6, screen-space indirect light 4.9). Memory footprint, peak: 1451 MB.

## Observations

- DEFECT: broken dark lines of about 1 pixel, exactly horizontal or vertical, across the flame seen near; tongues cut straight. The
  lines come from the temporal anti-aliasing (`2026-12-25-rtx-3070-ti-flame-lines-under-taa.md`), the straight sides from the field.
- The spread inside a launch is wide, the medians agree within 8 %.

## References

- Graphics doc 49, item `fire-and-explosion-volumes` (lot 3).
