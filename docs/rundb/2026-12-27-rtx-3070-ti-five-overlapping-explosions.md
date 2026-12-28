---
id: 2026-12-27-rtx-3070-ti-five-overlapping-explosions
title: Five overlapping explosions by how many stay volumes, RTX 3070 Ti
date: 2026-12-27
kind: measurement
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@93640271
  emeraude-engine: develop@ac66b091
  emeraude-base: develop@cde7bc5
idle: true (no build, no other instance, the desktop session open)
supersedes: []
tags: [explosion, volumetric, cost, overlap]
---

# Five overlapping explosions by how many stay volumes, RTX 3070 Ti

## Goal
What do five explosions which overlap cost since the light version of the explosions exists, and is a default of four volumes affordable?

## Setup
- One script on both machines: `physics-debug`, `--window-less` (1280 × 720), no layer, no sound, no CEF, a settings copy: screen-space lane, `TemporalAA/Enabled` true, the GPU profiler on, no vertical synchronization, no limit of the frame rate,
  `Core/Graphics/PostProcessing/Combustion/VolumeCount` at 32 (every explosion a volume), 4 (the default of a high-quality build), 2 (the other default), 0 (the films alone). One launch at a time, in the order 32, 4, 2, 4, 2, 0.
- Five barrels of 4 m of radius, 6 m apart, at 20 m of the camera: the case of `2026-12-26-apple-m6-overlapping-explosions-corrected`. Held at 450 ms for 20 s first, then at each age; 30 readings of `last` per case, the median [least - most].
- Then one launch at 0 which reads every zone, 9 s of rest before its first reading.

## Results
Seven launches, exit 0, 0 `[Error]`. Milliseconds; two values are the two launches.

| `Frame` | 32 | 4 | 2 | 0 |
|---|---|---|---|---|
| Nothing burns | (not settled) | 2.31 / 2.32 | 2.30 / 2.31 | 2.30 |
| 200 ms | 19.67 | 9.21 / 8.89 | 5.58 / 5.58 | 3.18 |
| 450 ms | 5.65 | 5.04 / 5.05 | 6.16 / 4.18 | 2.94 |
| 1000 ms | 6.26 | 5.62 / 5.63 | 4.32 / 4.33 | 2.94 |

| `VolumetricMediaEffect` | 32 | 4 | 2 | 0 |
|---|---|---|---|---|
| 200 ms | 16.72 [16.37 - 17.54] | 6.37 / 6.05 | 2.75 / 2.76 | 0.43 |
| 450 ms | 3.11 | 2.51 / 2.51 | 3.65 / 1.67 | 0.51 |
| 1000 ms | 3.77 | 3.12 / 3.15 | 1.84 / 1.86 | 0.54 |

At 200 ms the time is in the pass of every pixel (`media/full` 6.31 / 5.99 with 4), later in the reduced one.

The films alone, against the same scene without fire, by zone: at 200 ms `Frame` + 0.89, of which `VolumetricMediaEffect` 0.46 and `DeferredLights` 0.47; at 450 ms + 0.65, 0.54 and 0.16; at 1000 ms + 0.63, 0.55 and 0.13.

## Observations
- What the explosions cost outside of their pass is their light on the scene.
- With 2 volumes at 450 ms one launch marched every pixel (`media/full` 3.50) and the other the reduced pass (`media/reduced` 1.39): the case stands at the edge of the rule which chooses. Which two of the five were kept was not read.
- 32 at 200 ms, one launch: twice the 8.1 ms of 2026-12-26. Not explained, and not to be used: it is the first launch of the series, and the driver stretches long passes (item `long-gpu-passes-stretch-once-after-launch`).

## References
Graphics docs 49 (*The reduced pass*), 50 and 55; item `fire-and-explosion-volumes`; run `2026-12-27-apple-m6-five-overlapping-explosions`.
