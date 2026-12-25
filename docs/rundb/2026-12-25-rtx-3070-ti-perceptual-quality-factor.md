---
id: 2026-12-25-rtx-3070-ti-perceptual-quality-factor
title: The perceptual quality factor on a forest, a beach and Sponza
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@407e4be3 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-engine: develop@2f7cd996 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@4dd1a6b
idle: false (no build, no gate and no other test instance during the series; the desktop of the machine was open)
supersedes: []
tags: [perceptual-quality-factor, level-of-detail, shadows, rtgi, frame-time]
---

# The perceptual quality factor on a forest, a beach and Sponza

## Goal

What does an image gain when its algorithms follow one number, 1 while the picture rests and 0 while it moves too fast for its
details to be seen, and what does the eye lose?

## Setup

Ray-traced lane, 2880×1620, pinned exposure, drawing order by distance band in both columns. Each comparison is made inside ONE
launch, the factor held at 1, at 0.5 or at 0, or left to the camera; no number is compared between two launches. Scenes of the
testbed: `terrain` (`day-duration=100000,start-phase=25`), `water-world` (the beach at 24 mm, a dune at 130 and 461 mm), `sponza`
(first view). `Frame` and `ScenePass` are zones of the GPU profiler; ⚠️ `Frame` leaves the shadow maps out. "Whole frame" is the
time between two frames.

## Results

| Scene | Unit | Factor at 1 | At 0.5 | At 0, or following the motion |
|---|---|---|---|---|
| `terrain`, forest from the ground, still | `Frame` | 40.6 ms | | 33.0 ms (at 0) |
| `terrain`, panorama of 3 s at about 120°/s, first pass | `Frame` | 40.8 ms, 23 images/s | | 35.9 ms, 26 images/s (motion) |
| The same, second pass | `Frame` | 41.0 ms, 23 images/s | | 35.9 ms, 26 images/s (motion) |
| The same panorama, 95th centile / worst | whole frame | 56.4 / 75.9 and 55.9 / 74.5 ms | | 48.8 / 66.4 and 49.7 / 65.1 ms (motion) |
| `water-world`, beach, 24 mm | `Frame` | 19.5 ms | | 17.0 ms (at 0) |
| `water-world`, dune, 130 mm / 461 mm | `Frame` | 15.9 / 13.6 ms | | 14.5 / 12.3 ms (at 0) |
| `sponza`, first view, still | whole frame | 66.4 ms, 15.0 images/s | 56.0 ms, 17.9 | 45.6 ms, 21.9 (at 0) |

`sponza`, by pass, from 1 to 0: RTGI trace 38.9 → 19.8 ms, à-trous filter 3.3 → 1.8 ms, ray-traced reflections 4.7 ms unchanged
(they do not read the factor). Mean colours identical, 0 % of the pixels over 40 levels.

`terrain`, two of the eight tree models kept for the shadow alone, three times each in one launch, whole frames: 49.7 → 47.5 ms
at 1, 41.7 → 38.9 ms at 0; shadow triangles 15.2 M → 7.7 M; `ShadowMap/SunShadowMap` 9.0 → 6.7 ms.

Validation layer loaded, factor at 1 then 0 on `terrain`, `city` and `citadel`: 0 `VUID-`, exit 0. The console command accepts 0,
0.5, 1 and -1, refuses 2, -0.5, a word and an empty argument.

The eye (the author of the project, on the screen): forest, *"c'est vraiment fluide"*; beach, *"je ne vois pas le sable changer de
qualité […] et le mouvement est ultra fluide"*; `sponza`, off then on in the same window, *"c'est juste plus fluide avec les bugs du
raytracing connus"*; forest shadows, *"c'est acceptable à la première vision"*.

## Observations

- A first version took two levels of detail away everywhere: as fast, but the near trees were seen popping back at each stop. The
  foreground now never changes.
- The relief of a ground gains nothing by itself (`ScenePass` 5.21 → 5.18 ms on the beach): the gain there is the lighting's.
- The slowest frames of a panorama gain about 10 ms, which is what the hand feels.
- Not run: macOS, Windows, AMD, Intel; the flicker of the temporal effects at a change of quality was looked at, not measured.

## References

`docs/subsystems/graphics/47-perceptual-quality-factor.md`, `docs/shadow-mapping.md`,
`docs/rundb/2026-12-25-rtx-3070-ti-opaque-order-by-distance.md`.
