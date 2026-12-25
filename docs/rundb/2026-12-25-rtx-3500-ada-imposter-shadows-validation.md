---
id: 2026-12-25-rtx-3500-ada-imposter-shadows-validation
title: The shadows of the imposters and the switch at 150 m on Windows, RTX 3500 Ada - builds, validation layer, forest before and after, GPU zones
date: 2026-12-25
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 621.47, Vulkan 1.4.357; 'Intel(R) RaptorLake-S Mobile Graphics Controller', driver 101.7095, Vulkan 1.4.323"
build: Release (Debug for one validation run)
heads:
  projet-alpha: main@f013436e
  emeraude-engine: develop@5be82786 (the GPU zones on develop@e642f6cd)
  emeraude-base: develop@0d933b0 (the GPU zones on develop@0268bc6)
idle: true before each launch
supersedes: []
tags: [validation, vegetation, lod, imposter, shadows]
---

# The shadows of the imposters and the switch at 150 m on Windows, RTX 3500 Ada

## Goal

Do the far shadows and the closer switch build, validate and look right on Windows, and what do they cost there.

## Setup

`terrain`, `--window-less` 1280×720. A `day-duration=100000,start-phase=25,imposter-distance=250,distant-tree-shadows=false`; B `day-duration=100000,start-phase=25`;
C B with `distant-tree-shadows=false`. The speed without the layer, ray-traced lane, launches alternated A1 B1 A2 B2, two readings of 3 s. The GPU zones in a second series, A1 B1 A2 B2 C1 C2,
exposure pinned, the perceptual quality factor held at 1, 4 s per pose.

## Results

- Builds Release and Debug: 0 error, 0 warning. clang-tidy 21.1.6: 16 TUs, the one on-purpose finding (`static-cast-downcast`, `StandardResource::generateShadowAlphaTestCode()`).
  cppcheck: 0. Both steps answered `ENV`: two test files of emeraude-base were in no compile database of that tree.
- Validation layer loaded, 0 `VUID-`, 0 `[Error]`, exit 0: `terrain` in both lanes, `city` and `citadel` ray-traced, `terrain` in Debug.
- Intel UHD, `terrain`, screen-space, layer loaded, 460 m: 0 `VUID-`, exit 0, the same picture by eye, 4.6 images per second.
- `VK_FORMAT_R8G8B8A8_SNORM`, optimal tiling: Intel `0x8001dd83`, NVIDIA `0x1dd83`; colour attachment, sampled, linear filter, blit source and destination on both.

Images per second:

| Pose | A1 | B1 | A2 | B2 |
|---|---|---|---|---|
| 460 m | 58.5 58.9 | 50.9 51.5 | 54.6 56.6 | 50.5 50.6 |
| 330 m | 51.2 51.3 | 50.6 50.6 | 51.3 51.3 | 49.9 50.9 |
| 760 m | 59.2 58.2 | 50.3 49.3 | 56.3 56.6 | 47.5 44.2 |

GPU zones in ms, images per second and load of the GPU, the two launches of each case:

| Pose | | A | B | C |
|---|---|---|---|---|
| 460 m | Sun shadow maps | 3.15, 3.15 | 4.61, 4.62 | 1.88, 1.87 |
| | Frame (shadow maps outside) | 13.25, 12.94 | 9.45, 9.46 | 9.65, 9.65 |
| | Images per second | 57.0, 57.2 | 51.2, 49.4 | 58.2, 58.1 |
| | GPU load, % | 93, 93 | 73, 69 | 64, 67 |
| 330 m | Sun shadow maps | 3.81, 3.84 | 5.33, 5.34 | 2.60, 2.60 |
| | Frame | 15.60, 15.46 | 13.69, 14.53 | 13.13, 13.60 |
| | Images per second | 51.6, 51.9 | 50.4, 49.7 | 56.4, 56.7 |
| | GPU load, % | 100, 100 | 100, 99 | 85, 94 |
| 760 m | Sun shadow maps | 1.25, 1.25 | 2.34, 2.34 | 1.26, 1.26 |
| | Frame | 9.31, 8.85 | 8.80, 8.86 | 9.12, 9.05 |
| | Images per second | 57.4, 57.7 | 50.1, 49.0 | 57.6, 57.9 |
| | GPU load, % | 61, 55 | 56, 55 | 59, 59 |

**The logic cycle**, screen-space lane, camera still at 760 m, 60 s, two launches each: median 33.60 and 33.61 ms for A, 33.44 and 33.32 ms for B.

## Observations

- The arc of the switch is gone at 460 m; a weak change of hue is left on the left slope at 330 m. No straight line through a crown, no striped crown in seven views.
- **B is slower than A here** (−11 %, −2 %, −17 %), the opposite of the RTX 3070 Ti and of the Apple M6 at 460 and 330 m, and the drop comes with the far shadows: C runs like A or
  better. At 460 and 760 m the GPU is not the limit in B: it needs less time than in A at 460 m and is idle a third of the time. Something outside the GPU
  zones sets the pace. The CPU time of the rendering thread was not taken; the cause is not known.
- A faint darker outline around the smallest cloud at 460 m in the screen-space lane, four seconds after a move of the camera: not looked at.
- Not run: the base suite, include-what-you-use (not a Windows step), `city` and `citadel` in the screen-space lane, any speed on the Intel GPU.

## References

- `2026-12-25-rtx-3070-ti-imposter-shadows-and-switch-distance`, `2026-12-25-apple-m6-imposter-shadows-validation`; graphics topic 24-15e.
