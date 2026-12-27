---
id: 2026-12-27-rtx-3070-ti-fire-in-the-reflections
title: The flames and the explosions in the reflections, their picture and their cost on both lanes, RTX 3070 Ti
date: 2026-12-27
kind: ab
machines:
  - hardware: "Desktop, Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (+ Intel UHD 770)"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA GeForce RTX 3070 Ti', driver 'NVIDIA' (620.70.10), Vulkan 1.4.357"
build: Release (and a clang ASan + UBSan tree for the memory run)
heads:
  projet-alpha: main@e4460d3d
  emeraude-engine: develop@ac8d8392 with the working tree of the reflections
  emeraude-base: develop@1026c92
idle: true (the desktop's session open, no build and no other instance during the timings)
supersedes: []
tags: [explosion, flame, volumetric, reflections, ray-tracing, ab]
---

# The flames and the explosions in the reflections

## Goal
Do a mirror, a window and a car body show the fire next to them, in both lighting lanes and when it is behind the camera? What does it cost? Is it free of validation
errors and of memory errors?

## Setup
- `--window-less` (1280 x 720), `--disable-audio`, a settings copy (GPU profiler on). "Off" is `Core/Graphics/PostProcessing/Combustion/ReflectionsEnabled` at false, same build.
- Mirror: `light-and-shadow-debug`, `mirror-ground=true`, a barrel of 1.2 m held at 60, 200 and 400 ms; the camera in front of it, then with its back to it, looking at the floor.
- `city`, `revenants=0`: by night and by day, a barrel of 3 m near a car and a facade, four views, 70 and 300 ms.
- `game-logic`, a mirror ground, its wood fire.
- Timings: no vertical synchronization, no frame limit, 12 s of load first, the averages of `getGPUTimings()` read twice per age. The GPU held 1920 to 1950 MHz.

## Results
`VolumetricMediaEffect/reflected` (the march and its two passes of blur), in ms, two reads:

| View | 60 ms | 200 ms | 400 ms |
|---|---|---|---|
| Mirror, ray-traced lane | 0.22, 0.23 | 0.26, 0.28 | 0.28, 0.29 |
| Mirror, screen-space lane | 0.23, 0.23 | 0.26, 0.26 | 0.29, 0.28 |
| Mirror floor, explosion behind the camera (few rays reach it), ray-traced lane | 0.04, 0.04 | 0.08, 0.08 | 0.09, 0.09 |
| The same, screen-space lane | 0.04, 0.04 | 0.07, 0.07 | 0.08, 0.08 |
| `city`, a street, barrel of 3 m, ray-traced lane | 0.21, 0.21 | 0.28, 0.26 | 0.25, 0.26 |

The whole frame, ray-traced lane, on against off: mirror 7.19 / 6.93, 7.56 / 7.49, 7.84 / 7.60. The direct image of the explosion (`full`) does not change: 1.54 to 2.27 ms on, 1.55 to 2.27 off.

Pictures: the image is there in every view, the same in both lanes, by day and by night. The first construction, which went through the blur of the reflections, drew a red halo around the car and blots
along its edges; neither is left. One pass of sixteen taps left blots on the doors, two passes do not.

An explosion played live (not held), captured at once: no trail behind its reflection under the temporal anti-aliasing, nothing left after it.

Validation layer loaded, 0 `VUID-`, 0 error line: mirror, wood fire and city on both lanes, and the ray-traced reflections at full resolution
(`Reflections/RayTracing/PixelDoubling` at false: 0.33 ms behind the camera, one read).

AddressSanitizer and UndefinedBehaviorSanitizer, the lane switched live while an explosion burns (ray-traced, screen-space, none, ray-traced), then three explosions, one of them behind the camera: 0 error;
the leaks of libdbus and of the NVIDIA driver, known (2.2 KB, 4 allocations).

Last look, on the final code moved onto the newer heads (projet-alpha f9176aa7, emeraude-engine 00ca3777, emeraude-base 097b784): the mirror on both lanes, `city` by night and by day beside the
car and with the explosion behind the camera (it shows in the window in front). Validation layer loaded, 0 `VUID-`, 0 error line. The timings were not taken again.

## Observations
- A reflection closer than 5 cm was dropped by the ray-traced lane whatever its orientation, since 2026-09-13: a local variable hid the normal of the surface. Found by reading, seen on a
  picture (a black line at the foot of an object), fixed with this lot.
- ⚠️ A timing read right after a `screenshot()` is not one: the direct reduced pass (`game-logic`, camera with its back to the fire) gave 7.3 to 9.1 ms there, on the build of before the lot too, against 0.60
  one second before and one second after. The capture holds the GPU between the two timestamps. The table above was read without any capture.

## References
`docs/subsystems/graphics/53-fire-and-explosions-in-the-reflections.md`, item `fire-and-explosion-volumes`, runs `2026-12-27-rtx-3070-ti-explosions-at-rest`,
`2026-12-27-rtx-3070-ti-shadow-of-the-smoke`.
