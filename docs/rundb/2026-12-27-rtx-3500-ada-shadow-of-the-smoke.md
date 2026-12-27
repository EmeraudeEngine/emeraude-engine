---
id: 2026-12-27-rtx-3500-ada-shadow-of-the-smoke
title: The shadow of the smoke on Windows, its picture in both lanes, its cost and the first launch after the update, RTX 3500 Ada
date: 2026-12-27
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@3c9886d2
  projet-alpha.data: main@4972705
  emeraude-engine: develop@81ea1ddd; "before" in the loading times is develop@4f5b3625
  emeraude-base: develop@1026c92
idle: true (CPU 0 to 10 % and GPU 0 to 4 % before the launches; 86 C at the end of both cost runs, clocks not read)
supersedes: []
tags: [validation, explosion, smoke, volumetric, shadow, cost, pipeline]
---

# The shadow of the smoke on Windows

## Goal
Does the shadow which the smoke casts build with MSVC and draw in both lanes? Is it the same as on Linux, what does it cost, and does the scene take longer to load?

## Setup
`city`, `revenants=0`. The same script on each launch, `Core/Graphics/PostProcessing/Combustion/ShadowsEnabled` at true then false: seven pictures with the validation layer, in the ray-traced
lane then in the screen-space one (`Core/Graphics/PostProcessing/LightingLane`), then the times in the ray-traced lane without the layer, the GPU profiler on.
Loading: three launches of each version in turn, each version with an application cache of its own, empty at its first launch.

## Results
- Build (MSVC 14.44): 407 steps, 0 error, 0 warning.
- Pictures, four launches: "DONE 7 pictures; 0 wrong" each, 0 `VUID-` with the layer inserted, 0 `[Error]`, exit 0. The shadow falls at the same places as on Linux: no square, no band, no
  shadow detached from the smoke. At most 0.2 % of the blocks become brighter by more than 4 levels.
- With against without, rms out of 255 over blocks of 8 x 8:

| Lane | day-0 | day-1 | day-2 | night-18 | night-21 | night-24 | 33 at once |
|---|---|---|---|---|---|---|---|
| ray-traced | 14.28 | 21.05 | 29.06 | 5.63 | 7.93 | 3.42 | 10.37 |
| screen space | 12.84 | 19.91 | 26.74 | 6.42 | 9.58 | 4.15 | 10.63 |

- Times in milliseconds, ray-traced lane, without -> with, mean of two readings, one launch of each side (`DeferredLights` is a zone inside `ScenePass`):

| Explosions, age | Frame | `ScenePass` | of which `DeferredLights` | `VolumetricMediaEffect` | the pass which writes the shadow |
|---|---|---|---|---|---|
| 1 at 300 ms | 7.15 -> 7.24 | 2.15 -> 2.23 | 0.17 -> 0.21 | 0.72 -> 0.71 | 0.007 |
| 4 at 300 ms | 10.33 -> 11.06 | 2.19 -> 2.97 | 0.20 -> 0.76 | 3.87 -> 3.79 | 0.014 |
| 8 at 300 ms | 13.05 -> 15.81 | 2.29 -> 5.05 | 0.26 -> 2.51 | 6.47 -> 6.30 | 0.020 |
| 1 at 1100 ms | 7.35 -> 7.42 | 2.15 -> 2.24 | 0.17 -> 0.20 | 0.91 -> 0.89 | 0.007 |
| 4 at 1100 ms | 14.35 -> 14.35 | 2.22 -> 2.51 | 0.21 -> 0.29 | 7.83 -> 7.55 | 0.015 |
| 8 at 1100 ms | 18.73 -> 18.98 | 2.30 -> 2.93 | 0.27 -> 0.44 | 12.14 -> 11.72 | 0.021 |

- Loading, seconds from the launch until the camera answers / from the request until the explosions are ready:

| Launch | Before | After |
|---|---|---|
| 1 (application cache empty) | 33.7 / 4.5 | 62.1 / 29.7 |
| 2 | 24.4 / 7.0 | 27.6 / 9.8 |
| 3 | 18.2 / 1.7 | 19.5 / 1.8 |

  At the first launch the resources end at the same time (33.0 and 33.7 s); after them, 294 "Slow pipeline creation" warnings with the new version, 26.3 s in all on one thread, 0 with the old one.

## Observations
- The same cost as on the RTX 3070 Ti, one dear case: eight explosions in full fire.
- ⚠️ The two first launches are not equal: the driver keeps a cache of its own, which was not emptied and had most likely seen the pipelines of the old version. The 28 s are what one
  pays once after an update which touches every lit shader, not a proof that the new shaders are slower to build.
- The next launches: 3.2 and 1.3 s more, one pair each with "after" always second: too little to conclude.
- In screen space a ledge beside the street lamp is black where the ray-traced lane shows it lit, with the shadow off too: the lane, not the smoke.
- Not run: Debug, the Intel UHD, a window, the cost in screen space, the smoke in other demos.

## References
- Graphics doc 52 § The shadow of the smoke; runs `2026-12-27-rtx-3070-ti-explosions-at-rest`, `2026-12-27-apple-m6-shadow-of-the-smoke`.
- Item `logic-stalls-on-runtime-pipeline-compile` (the pipelines prepared one after the other).
