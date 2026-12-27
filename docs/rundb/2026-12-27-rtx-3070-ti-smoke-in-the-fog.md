---
id: 2026-12-27-rtx-3070-ti-smoke-in-the-fog
title: The smoke of an explosion and a cloud laid by the fog at their own distance, picture and cost, RTX 3070 Ti
date: 2026-12-27
kind: ab
machines:
  - hardware: "Desktop, Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (+ Intel UHD 770)"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA GeForce RTX 3070 Ti', driver 'NVIDIA' (620.70.10), Vulkan 1.4.357"
build: Release (and a clang ASan + UBSan tree for the memory run)
heads:
  projet-alpha: main@f9176aa7, with the option `cloud` of the demo for the runs which name it
  emeraude-engine: develop@9cf1c17a ("before"), the same with the working tree of the media layer ("after")
  emeraude-base: develop@7bc5c92
idle: true for the timings (the desktop's session open, no build and no other instance); false for the pictures (a build beside them)
supersedes: []
tags: [explosion, clouds, fog, participating-medium, ab]
---

# The smoke of an explosion and a cloud laid by the fog at their own distance

## Goal
Is the outline of what stands behind still cut in the smoke, with both fogs and in both lighting lanes? What does it cost? Is it free of validation errors and of memory errors?

## Setup
- `light-and-shadow-debug`, `--window-less` (1280 x 720), `--disable-audio`, a settings copy (GPU profiler on, 60 images per second for the pictures).
- Camera at (0, 1.2, 8) looking at (0, -1, 0); `BlastVolume.detonate(A, 0, 1.6, 1.5, barrel, 1.2, 0, 7)`, held at 40, 200 and 900 ms.
- The marched fog (`VolumetricScatteringEffect`, the one the demo runs), the closed form (`PostProcess.select(Fog, AtmosphericFogEffect)`), none (`PostProcess.disable(Fog)`).
- `cloud=true`: a cloud 14 m wide behind the trunk; the camera at 9 m, 3.2 m and 40 m.
- Timings: no vertical synchronization, no frame limit, no validation layer, 12 s of load first, the averages of `getGPUTimings()` read twice per view. The GPU held 1950 MHz.

## Results
Mean brightness (0 to 255) in the smoke on each side of the outline of the trunk, 7 pixels wide, 25 rows, and the step between them:

| | Without fog | Marched, before | after | Closed form, before | after |
|---|---|---|---|---|---|
| Ground behind, 200 ms | 109.1 / 107.7: 1.4 | 78.8 / 102.8: 24.0 | 106.5 / 105.4: 1.1 | 179.5 / 127.8: 51.7 | 120.1 / 118.4: 1.8 |
| Ground behind, 900 ms | 78.1 / 76.8: 1.3 | 56.6 / 73.2: 16.6 | 73.6 / 74.6: 1.1 | 172.9 / 105.0: 67.9 | 101.4 / 95.4: 6.0 |
| Sky behind, 200 ms | 114.2 / 94.1: 20.2 | 44.0 / 89.5: 45.6 | 111.5 / 91.5: 20.0 | 120.7 / 115.5: 5.2 | 125.4 / 109.5: 15.9 |
| Sky behind, 900 ms | 80.1 / 89.5: 9.4 | 35.9 / 85.5: 49.6 | 77.9 / 87.1: 9.2 | 89.3 / 112.1: 22.8 | 97.4 / 105.0: 7.6 |

Without fog, before against after: 0.05 to 0.08 level of mean difference over the picture. Without any explosion, before against after: 0.1 to 0.3 level per band of 72 rows, the band of the
on-screen messages set aside.

GPU time, in ms, two reads:

| View | `VolumetricScatteringEffect` before | after | `VolumetricMediaEffect` before | after |
|---|---|---|---|---|
| No explosion | 0.312, 0.315 | 0.317, 0.312 | 0.038, 0.038 | 0.036, 0.036 |
| 8 m | 0.307, 0.313 | 0.326, 0.328 | 1.978, 2.427 | 1.975, 1.973 |
| 1.7 m | 0.305, 0.306 | 0.352, 0.353 | 1.622, 1.646 | 1.597, 1.629 |

`AtmosphericFogEffect` at 1.7 m: 0.028, 0.028 before, 0.040, 0.041 after.

Validation layer loaded, 0 `VUID-`, 0 error line: the barrel with both fogs, the cloud and the barrel in the ray-traced and in the screen-space lane.

AddressSanitizer and UndefinedBehaviorSanitizer, the fog changed, switched off and on, the media switched off and on, the lane switched live (ray-traced, screen-space, none, ray-traced) while an explosion
burns: 0 error; the leaks of libdbus and of the NVIDIA driver, known (2.2 KB, 4 allocations).

## Observations
- Where the sky is behind, the step which is left is the one of the picture without fog: the smoke is thin there and the trunk is really seen through it. A step alone is no defect, its excess is.
- The first average of `VolumetricMediaEffect` read 2.5 s after the fog is switched off is high on both builds (4.2 ms before, 6.7 ms after), the next one, 1.5 s later, is 1.7 ms on both. Not kept;
  its cause was not looked for.
- One pixel holds one distance: the cloud behind the smoke is fogged with it where both share a pixel. Not visible in these pictures.

## References
`docs/subsystems/graphics/54-the-media-in-the-fog.md`, item `fog-takes-the-smoke-for-its-background` (closed by this work), runs `2026-12-27-rtx-3070-ti-fire-in-the-reflections`,
`2026-12-27-apple-m6-fire-in-the-reflections`.
