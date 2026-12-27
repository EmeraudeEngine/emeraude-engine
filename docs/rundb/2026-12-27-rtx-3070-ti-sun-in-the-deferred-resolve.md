---
id: 2026-12-27-rtx-3070-ti-sun-in-the-deferred-resolve
title: The sun shaded once per pixel from the G-buffer, against its forward passes - speed and pictures
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads (36 MB of L3), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@a09d5909
  emeraude-engine: develop@8f7859f7 + the change measured here, not committed at the time of the run
  emeraude-base: develop@be18a82
idle: true (the speed measurements only: the desktop session open, no build, no other instance; load average 2)
supersedes: []
tags: [performance, gpu, deferred, directional-light, shadows, fidelity]
---

# The sun shaded once per pixel from the G-buffer, against its forward passes

## Goal

Does the resolve of the directional lights give the images per second that `2026-12-27-rtx-3070-ti-cost-of-the-sun-pass` promised, and the same picture?

## Setup

- `--window-less` (1280×720), ray-traced lane, the launch pose, the perceptual quality factor held at 1. The two paths in ONE launch, switched by
  `Core.RendererService.setDeferredDirectionalLights()`.
- Speed: no layer, no frame limit, the GPU profiler on; seven pairs of 1.6 s windows, the order reversed at each pair. `terrain
  day-duration=100000,start-phase=16`, the others with their defaults.
- Pictures: validation layer loaded, exposure pinned, the scene paused; first with every scene effect bypassed ("raw"). The same path captured twice gives
  the same picture to the bit: every difference below is the path's.

## Speed

Median (extremes) of seven windows:

| | sponza | terrain | city | citadel |
|---|---|---|---|---|
| images per second, forward | 51.7 (41.6 - 52.0) | 51.8 (49.1 - 52.4) | 71.9 (71.4 - 72.1) | 94.9 (89.4 - 95.3) |
| images per second, resolved | 58.4 (55.1 - 58.9) | 58.7 (54.4 - 60.0) | 78.5 (76.0 - 79.3) | 99.4 (98.8 - 100.1) |
| gain | 13 % | 13 % | 9 % | 5 % |
| `ScenePass`, forward (ms) | 4.91 | 8.63 | 3.25 | 3.53 |
| `ScenePass`, resolved (ms) | 2.60 | 6.14 | 2.00 | 3.07 |
| `DeferredLights`, forward: the lamps alone (ms) | 0.22 | none | 0.07 | 0.06 |
| `DeferredLights`, resolved (ms) | 0.37 | 0.24 | 0.22 | 0.20 |

The profiler keeps the last value of a zone which no longer runs: `terrain` has no lamp, so its forward state runs no `DeferredLights`. The seven pairs of every scene go the same way.

A second series, the same day and the same protocol, after `DeferredLightResolve::selectPunctualLights()` and `Scene::renderLightedSelection()` were split into smaller functions: the gain is the same.

| | `sponza` | `terrain` | `city` | `citadel` |
|---|---|---|---|---|
| images per second, forward | 51.1 (49.9 - 51.4) | 52.1 (43.9 - 52.6) | 72.5 (67.4 - 72.9) | 95.2 (94.6 - 96.4) |
| images per second, resolved | 57.8 (57.6 - 58.4) | 59.8 (58.6 - 60.4) | 79.1 (69.0 - 79.8) | 99.5 (98.9 - 100.0) |

## Pictures

Raw pictures, pixels out of 921 600 whose largest channel differs by more than 8 and by more than 32 levels:

| | > 8 | > 32 | where |
|---|---|---|---|
| city | 165 | 6 | foliage, isolated pixels |
| citadel | 3 | 0 | |
| sponza (before the depth steps) | 1566 | 504 | ivy, isolated pixels |
| relief | 983 | 1 | |
| terrain, low sun, shore and overview | 714 and 1589 | 21 and 4 | far slopes |
| terrain, high sun, shore and overview | 37 337 and 78 397 | 278 and 345 | far slopes, brighter |
| terrain, high sun, looking down into shallow water (caustics) | 1 | 0 | |
| water-world | 4194 | 545 | the palms' shadows on the far island |
| game-logic in daylight, the smoke of an explosion and its shadow | 38 | 2 | |
| city, `NormalOffsetScale` 1.5 | 220 | 4 | one patch |

0 `VUID-` in every run.

**The depth steps of the shadow lookup**, `terrain`, high sun, pixels darker than the forward picture by more than 20 levels, shore and overview:

| steps | shore | overview |
|---|---|---|
| 1 | 4441 | 1744 |
| 2 | 717 | 216 |
| 4 (kept) | 161 | 69 |

Without any step, sun at the horizon, the shore view had 13 552 pixels beyond 8 levels.

**Who is right on the brighter slopes**: against the picture without any shadow map, on the 36 172 and 77 657 pixels which the resolve lights more, the median distance is
1 and 7 levels for the resolve, 12 and 17 for the forward pass.

**What the steps cost**: `water-world`, shadow kept where the forward picture has some: 77 % on the far island, 98 % on the near shore.

**Sponza's ivy**, probes in the shaders, shadow maps off:

- a sun which gives the same value to every surface: 1219 pixels receive it twice in forward, 34 less than once;
- the normal the forward sun uses is not the one the visible surface wrote on 6052 pixels; the one the resolve reads, on 47 others;
- an explicit `demote` in place of every `discard`: the same pictures, to the counts.

**On top of 847ba406 (the films of the explosions)**, one launch per scene, the forward and the resolved sun on the same held explosion, exposure pinned, the sky's clock stopped, the simulation paused, full pictures. Pixels which differ by more than 8 and by more than 32 levels; "noise" is the forward sun against itself:

| Case | Screen-space lane | Ray-traced lane | Noise |
|---|---|---|---|
| city, sun at 9 degrees, a missile against a facade, held at 1200 ms | 3 and 0 | 1 and 0 | 1 and 0 |
| city, sun at 9 degrees, a barrel in the street, held at 1600 ms | 0 and 0 | 0 and 0 | 1 and 0 |
| city, noon, the same barrel | 756 and 16 | 790 and 28 | 24 and 0 |
| city, noon, the trees and a far tower | 2511 and 75 | 2568 and 88 | 70 and 2 |
| light-and-shadow-debug, a barrel in the fog, held at 200 ms | 1848 and 3 | not run | 136 and 2 |

None of these differences lies in the smoke, in its shadow or in the fire: at noon they are a sunlit tower far away (not seen by eye), the leaves and the grain of the road; in the fog, isolated pixels of the far floor. No seam between a forward surface and a resolved one under the same smoke. `sponza`, `city` and `terrain` give the counts of the table above again. 0 `VUID-` in every run.

`terrain` with the temporal anti-aliasing on, the sea bed seen through shallow water: 0 pixel beyond 8 levels (at most 4), so the reactive mask of the caustics is still written. At the surface of the water: 11 980, on the far slopes and their reflection. `sponza` under AddressSanitizer (clang), both paths, the shadow maps switched off and on: 0 report, a clean exit.

## Observations

- The gain is under the first estimate on `terrain` (68 to 76 images per second hoped): its distant trees keep their forward sun.
- One view and one hour are not a proof: one depth step looked enough under a sun at the horizon.
- Why the forward sun of the ivy uses another normal is not known.
- Two still scenes differ from one launch of the SAME binary to the next: `light-and-shadow-debug light-projection=true` (0 or 1064 pixels, an animated sprite) and `beams` (16179 to 18085 pixels). The differences between the binary of before and the new one (1281 and 14617 pixels, both with the sun forward) lie in the same zones: these two scenes prove nothing either way.

## References

- Topic doc `docs/subsystems/graphics/56-deferred-directional-lights.md`, item `mrt-single-pass-deferred`, item `reversed-z-depth`.
- `2026-12-27-rtx-3070-ti-cost-of-the-sun-pass`.
