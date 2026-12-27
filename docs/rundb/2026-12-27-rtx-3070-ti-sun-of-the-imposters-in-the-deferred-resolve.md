---
id: 2026-12-27-rtx-3070-ti-sun-of-the-imposters-in-the-deferred-resolve
title: The sun of the distant trees resolved from the G-buffer, their relief in the depth - speed, pictures and stability
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads (36 MB of L3), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@773c2cb8
  emeraude-engine: develop@159a7815 + the change measured here, not committed at the time of the run
  emeraude-base: develop@be18a82
idle: true (the speed measurements only - the desktop session open, no build, no other instance; load average 1.6 to 3)
supersedes: []
tags: [performance, gpu, deferred, directional-light, imposters, depth, temporal-stability]
---

# The sun of the distant trees resolved from the G-buffer, their relief in the depth

## Goal

What does `terrain` gain when its imposters leave the forward sun, is the light the same, and does a depth which changes from pixel to pixel make the
woods shimmer?

## Setup

- "Before" is the engine at 195450cf (the sun resolved, the imposters forward): the same code as 159a7815, which adds documents only.
- `--window-less` (1280×720), `terrain day-duration=100000,start-phase=16`, the perceptual quality factor held at 1. Poses: the launch pose; 460 m high
  (0, 460, 0) looking at (700, 150, 700); 760 m high (0, 760, 0) looking at (900, 150, 300).
- **Speed**: five launches of each program, alternated (old new, new old, …), the temporal antialiasing on, no layer, no frame limit, the GPU profiler on; per launch
  and pose, two windows of 1.6 s. The figure of a launch is the mean of its windows.
- **Pictures**: validation layer loaded, exposure pinned, the scene paused, the temporal antialiasing off; "raw" = every scene effect bypassed. `clouds=false`.
- **Stability**: 30 images per second on both sides, the temporal antialiasing on, `clouds=false`. 16 still images, then 32 images flying sideways at 10 m/s, the last one compared
  with the mean of 16 images taken from the same place once settled (the two view matrices are equal).

## Results

**Speed**, median (extremes) of five launches:

| | launch pose | 460 m | 760 m |
|---|---|---|---|
| images per second, before | 59.7 (57.1 - 60.1) | 50.5 (49.5 - 52.7) | 61.8 (59.6 - 63.6) |
| images per second, after | 71.3 (69.2 - 72.9) | 90.4 (87.6 - 91.6) | 134.8 (128.1 - 135.4) |
| gain | 19 % | 79 % | 118 % |
| `ScenePass`, before / after (ms) | 6.16 / 3.33 | 11.28 / 2.30 | 10.84 / 2.17 |
| `DeferredLights`, before / after (ms) | 0.24 / 0.27 | 0.15 / 0.39 | 0.21 / 0.33 |
| all GPU zones, before / after (ms) | 16.98 / 14.28 | 20.01 / 11.26 | 16.43 / 7.68 |

No other zone moves by more than 0.15 ms at 460 m.

**Mean level of the pictures** (0 to 255), before → after:

| | raw | with every effect |
|---|---|---|
| 460 m, ray-traced lane | 51.21 → 51.18 | 55.39 → 55.38 |
| 760 m, ray-traced lane | 49.03 → 48.97 | 53.79 → 53.78 |
| 460 m, ray-traced lane, a first series | 56.77 → 56.75 (the old program against itself: 56.78) | not run |
| 760 m, ray-traced lane, a first series | 48.78 → 48.94 (against itself: 48.82) | not run |
| 460 m, screen-space lane | 51.20 → 51.20 | 53.64 → 53.02 |
| 760 m, screen-space lane | 48.90 → 49.09 | 51.32 → 51.23 |
| `citadel`, launch pose and 120 m high | 33.08 → 33.08, 57.40 → 57.39 | 39.32 → 39.32, 61.16 → 61.16 |
| `city`, sun at 14 degrees, launch pose, 120 m and 60 m high | 9.76 → 9.76, 104.22 → 104.15, 76.26 → 76.24 | 14.86 → 14.86, 109.84 → 109.76, 80.23 → 80.22 |

Isolated pixels of the woods differ (30 435 beyond 8 levels at 460 m, 36 282 at 760 m, 4271 and 3113 for the old program against itself): where two crowns cross, the nearest leaf is drawn now, no longer the nearest card.
In `city` the differences lie in the waves of the sea.

**Without any shadow map**, the forward and the resolved sun of the new program: 62.63 and 62.52 at 460 m, 66.48 and 66.41 at 760 m.

**The four depth steps of the shadow lookup**, at 760 m, resolved over forward in one launch: 47.54 → 50.04 (+5.3 %) with them, 47.52 → 48.94 (+3.0 %) without.

**Stability**, share of the pixels beyond 8 levels and beyond 16, before → after:

| | still, peak to peak of 16 images | in flight, against the settled image |
|---|---|---|
| 460 m, ray-traced lane | 0.90 → 0.97 %, 0.08 → 0.10 % | 17.13 → 17.18 %, 5.20 → 5.28 % |
| 760 m, ray-traced lane | 0.59 → 0.61 %, 0.23 → 0.24 % | 11.89 → 12.03 %, 2.56 → 2.63 % |
| 460 m, screen-space lane | 0.82 → 0.85 %, 0.08 → 0.10 % | 16.85 → 16.00 %, 4.99 → 4.49 % |
| 760 m, screen-space lane | 0.61 → 0.63 %, 0.25 → 0.25 % | 11.51 → 11.38 %, 2.41 → 2.32 % |

0 `VUID-` in every run with the layer.

The first two rows and `Selection` below: the change on top of engine develop@90846a59 and projet-alpha main@51670d07. Every other figure: on top of the heads above.

**Selection**: one cell of distant trees outlined at 460 m, 977 → 975 pixels of outline, the same shape. **AddressSanitizer** (clang), `terrain`, both paths, the shadow maps
switched off and on: 0 report, a clean exit.

## Observations

- ⚠️ The level of a "raw" picture depends on what ran before it: 51.2 or 56.8 at 460 m, with both programs. The effects bypassed, the raster gets its own indirect diffuse light back, but
  the LOGIC thread decides it, and a paused scene does not run it. A series which keeps the bypass from one pose to the next has it from the second pose
  on; a series which turns the effects on in between never has it. Compare pictures taken by the same sequence only.
- The forward sun was drawn again over every card, most of them behind others: the more woods in the picture, the larger the gain.
- With every effect of the screen-space lane the woods are 1.2 % darker at 460 m, 0.2 % at 760 m: an effect which reads the depth now finds the leaves instead of a flat card. Which one was not isolated.
- `Act.setPosition()` sets the view straight again: a step aside made with it is another view, not a motion. A held key (`keyDown`) flies; wait a second after `keyUp` before
  placing the camera, or it slides on (0.83 m here).
- `city` starts at night: without `CelestialClock.setTimeOfDay()` its pictures say nothing of the sun.
- One launch per case for the pictures and the stability. Not measured: AMD, macOS, Windows, other sizes than 1280×720.

## References

- Topic doc `docs/subsystems/graphics/56-deferred-directional-lights.md` § The imposters, topic `24-15e`, item `mrt-single-pass-deferred`.
- `2026-12-27-rtx-3070-ti-sun-in-the-deferred-resolve`, `2026-12-25-rtx-3070-ti-imposter-lit-after-the-filter`.
