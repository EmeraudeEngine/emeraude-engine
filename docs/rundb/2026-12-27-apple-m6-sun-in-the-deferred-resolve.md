---
id: 2026-12-27-apple-m6-sun-in-the-deferred-resolve
title: The sun shaded once per pixel from the G-buffer, against its forward passes, on macOS, Apple M6
date: 2026-12-27
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (Debug compiled, not run)
heads:
  projet-alpha: main@f0269354
  emeraude-engine: develop@195450cf
  emeraude-base: develop@be18a82
idle: true for the timings (one-minute load 1.51, 1.44, 1.54 and 0.98 before the four launches)
supersedes: []
tags: [performance, validation, lighting, deferred, tile-based-gpu, macos]
---

# The sun shaded once per pixel from the G-buffer, on Apple M6

## Goal

The resolve cuts the scene pass in two in every sunlit scene, which a tile-based GPU pays with a store and a load of its attachments. Is the resolve still a gain there, and is the picture the same?

## Setup

- `--window-less` (1280 x 720), `--disable-cef`, screen-space lane (no ray tracing on this device).
- One launch per scene; the path switched live by `Core.RendererService.setDeferredDirectionalLights(0 / 1)`.
- Speed: no layer, no vertical synchronization, no frame limit, the GPU profiler on (settings copy); seven pairs, the order reversed at each pair, windows of 2.4 s after 0.8 s of settling. `terrain` with `day-duration=100000,start-phase=16`.
- Pictures: validation layer loaded, exposure pinned (f/8, 0.004 s, ISO 100), perceptual quality factor held at 1, the simulation paused, the launch pose, scene effects bypassed; `terrain` with `sea=true` as well.

## Speed

Median (extremes) of seven windows:

| | `sponza` | `terrain` | `city` | `citadel` |
|---|---|---|---|---|
| images per second, forward | 31.00 (30.67 - 31.07) | 30.99 (30.57 - 31.14) | 38.08 (38.00 - 38.53) | 43.42 (43.21 - 44.02) |
| images per second, resolved | 40.18 (40.09 - 40.23) | 35.19 (35.16 - 35.55) | 44.22 (43.95 - 44.35) | 45.49 (45.32 - 45.68) |
| gain, pair by pair | 29.3 to 31.0 % | 13.2 to 15.6 % | 15.1 to 16.6 % | 3.8 to 5.0 % |
| `ScenePass`, forward (ms) | 15.92 | 10.70 | 9.28 | 7.15 |
| `ScenePass`, resolved (ms) | 8.40 | 6.54 | 5.71 | 6.14 |
| `DeferredLights`, forward (ms) | 0.43 | not run | 0.09 | 0.10 |
| `DeferredLights`, resolved (ms) | 1.00 | 0.74 | 0.65 | 0.78 |
| `Frame`, forward (ms) | 27.29 | 23.48 | 17.62 | 14.04 |
| `Frame`, resolved (ms) | 19.77 | 19.36 | 14.04 | 13.08 |

The 28 pairs go the same way. In the launch of `terrain` two clouds were missing, on both sides alike (see Observations).

Memory, `sponza`: the footprint does not move with the switch (7243 to 7247 MB forward, 7242 MB resolved, alternated three times in one launch; peak 9555 MB; GPU memory 3166.8 MiB in both).

## Pictures

Raw pictures, pixels out of 921 600 whose largest channel differs by more than 2, 8 and 32 levels, resolved against forward. The forward picture against itself: 0 in the four scenes.

| | > 2 | > 8 | > 32 | where |
|---|---|---|---|---|
| `sponza` | 3006 | 1543 | 968 | ivy, isolated pixels |
| `city` | 634 | 14 | 7 | |
| `water-world` | 22 793 | 3893 | 535 | palms and their shadows on the far island |
| `terrain` | 10 794 | 4539 | 291 | far slopes seen between the trees, mostly brighter; isolated pixels of leaves |

0 `VUID-` in every run. No surface turned black, no stripe on a near surface, the sun never goes out.

## Observations

- The gain is larger than on the desktop card for `sponza` (30 % against 13 %): the forward pass per object costs this GPU more than the cut of the pass. The cost of the cut alone was not isolated.
- Not of this change: `terrain` fills the 32 places of the reduced bindless 3D array with its 32 clouds, and the shadow of the smoke of the explosions asks for two more. Either the smoke shades nothing or clouds are not drawn, one or the other from one launch to the next.
- Not run: Debug, sanitizers, other sizes, other poses than the launch one, a second launch of the timings.

## References

- Topic doc `docs/subsystems/graphics/56-deferred-directional-lights.md`, item `mrt-single-pass-deferred`.
- `2026-12-27-rtx-3070-ti-sun-in-the-deferred-resolve`.
