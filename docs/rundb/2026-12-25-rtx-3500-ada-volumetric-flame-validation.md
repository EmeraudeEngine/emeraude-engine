---
id: 2026-12-25-rtx-3500-ada-volumetric-flame-validation
title: The volumetric flame on Windows, RTX 3500 Ada - builds, base suite, validation layer, resize, cost, and dark outlines across the flame
date: 2026-12-25
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 'NVIDIA' (621.47), Vulkan 1.4.357"
build: Release (Debug for the resize)
heads:
  projet-alpha: main@46adbd9
  emeraude-engine: develop@5ef4099a
  emeraude-base: develop@aa9b811
idle: true before each launch (CPU 2 to 7 %, GPU 1 to 2 %, mains power)
supersedes: []
tags: [validation, fire, volumetric, post-process, taa]
---

# The volumetric flame on Windows, RTX 3500 Ada

## Goal

Does the volumetric wood fire build with MSVC, validate, survive a resize and look right on Windows, and what does it cost there?

## Setup

- `game-logic`, 1280 × 720. Function: Release, headless, `fire=sprite`, the validation layer loaded, six switches 0.12 s apart.
- Resize: Debug, windowed, `fire=volume`, 1280 × 720, then 900 × 520, then 1600 × 900, the layer loaded.
- Cost: Release, headless, no layer, two launches, the second with the poses in reverse order, 40 readings of the zone
  `VolumetricMediaEffect` for each pose.

## Results

- MSVC 14.44: Release and Debug 967 / 967, 0 error, 0 warning. Base suite: 3098 run, 3092 passed, 6 skipped, 0 failed.
- 0 `VUID-`, 0 error, no assertion, exit 0 in both configurations; the flame is right after each resize.
- Cost in milliseconds, median [least - most]:

| Pose | Launch 1 | Launch 2 |
|---|---|---|
| Out of view | 0.037 [0.036 - 0.038] | 0.037 [0.036 - 0.038] |
| 5.5 m | 0.441 [0.391 - 0.543] | 0.438 [0.412 - 0.483] |
| 3 m | 0.567 [0.457 - 0.634] | 0.555 [0.486 - 1.447] |
| 1.5 m | 0.792 [0.673 - 1.111] | 0.788 [0.715 - 0.998] |

## Observations

- DEFECT: black borders of 1 to 3 pixels around the small far things behind the flame, thin vertical lines, one horizontal line at the
  far edge of the ground; yellow where the tongue is bright. In Release and in Debug, at the three sizes. The cause and its
  correction: `2026-12-25-rtx-3070-ti-flame-lines-under-taa.md`.
- The core of the flame is a flat yellow in every near picture (item `tone-mapper-never-desaturates-highlights`).
- A first picture taken 1 s after a camera move, on a cold pipeline cache, is motion-blurred.
- A dark patch over a white statue in one picture, absent from the others: not investigated.

## References

- Graphics doc 49, item `fire-and-explosion-volumes` (lot 3).
