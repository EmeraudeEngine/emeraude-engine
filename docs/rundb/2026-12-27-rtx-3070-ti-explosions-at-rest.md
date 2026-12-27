---
id: 2026-12-27-rtx-3070-ti-explosions-at-rest
title: What an explosion costs on a machine at rest - its lit smoke, the shadow of its smoke, its sparks, RTX 3070 Ti
date: 2026-12-27
kind: ab
machines:
  - hardware: "Desktop, Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (+ Intel UHD 770)"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA GeForce RTX 3070 Ti', driver 'NVIDIA' (620.70.10), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@3c9886d2
  projet-alpha.data: main@4972705
  emeraude-engine: develop@81ea1ddd; "before the lit smoke" is develop@8d8533f5
  emeraude-base: develop@1026c92
idle: true (every application closed; the desktop, a terminal and the system monitor, at most a quarter of one core; load 0.67 to 1.32 and the GPU 0 to 9 % busy before each launch)
supersedes: []
tags: [explosion, smoke, volumetric, shadow, sparks, cost, ab]
---

# An explosion on a machine at rest

## Goal
The times taken so far for the lit smoke, the shadow of the smoke and the sparks came from a desktop in use (runs `2026-12-26-rtx-3070-ti-lit-smoke-of-the-explosions`,
`2026-12-27-rtx-3070-ti-shadow-of-the-smoke`, `2026-12-26-rtx-3070-ti-sparks-of-the-explosions`). What are they at rest? This run replaces their times, not their pictures.

## Setup
- `--window-less` (1280 x 720), `--disable-audio`, `--disable-cef`, no validation layer, a settings copy with the GPU profiler on and the vertical synchronization off. `city`,
  `revenants=0`, ray-traced lane, exposure pinned.
- In each launch the GPU is loaded for 20 s before the first reading. One launch at a time, nine in all, the two sides of a pair in turn: A, B, A, B.
- Each number below is the mean of four readings (two launches, two readings of each); "spread" is the largest minus the smallest of the four.

## Results

### The shadow of the smoke
Barrels side by side by night, held at an age. "Without" is `Core/Graphics/PostProcessing/Combustion/ShadowsEnabled` at false, same build. Milliseconds, without -> with (`DeferredLights`
is a zone inside `ScenePass`):

| Explosions, age | Frame | `ScenePass` | of which `DeferredLights` | `VolumetricMediaEffect` | the pass which writes the shadow |
|---|---|---|---|---|---|
| 1 at 300 ms | 7.99 -> 8.05 | 2.42 -> 2.52 | 0.17 -> 0.21 | 0.73 -> 0.75 | 0.007 |
| 4 at 300 ms | 11.76 -> 12.70 | 2.54 -> 3.38 | 0.21 -> 0.79 | 4.35 -> 4.38 | 0.014 |
| 8 at 300 ms | 14.10 -> 16.98 | 2.66 -> 5.55 | 0.27 -> 2.59 | 6.51 -> 6.49 | 0.021 |
| 1 at 1100 ms | 8.18 -> 8.51 | 2.43 -> 2.60 | 0.17 -> 0.21 | 0.91 -> 0.95 | 0.006 |
| 4 at 1100 ms | 16.33 -> 16.26 | 2.73 -> 2.87 | 0.22 -> 0.30 | 8.63 -> 8.58 | 0.021 |
| 8 at 1100 ms | 20.14 -> 20.62 | 2.80 -> 3.46 | 0.27 -> 0.50 | 12.22 -> 12.14 | 0.033 |

Spread: `Frame` 0.1 to 1.3, `ScenePass` 0.07 to 0.52, `DeferredLights` 0.00 to 0.15.

### The light in the smoke
One barrel of 4 m at 15 m, `VolumetricMediaEffect`, before the lit smoke -> now, and the three passes which light the smoke:

| | 130 ms | 330 ms | 1000 ms |
|---|---|---|---|
| by day | 1.27 -> 1.35 | 1.44 -> 1.47 | 2.04 -> 2.01 |
| by night | 0.93 -> 1.05 | 1.19 -> 1.29 | 1.70 -> 1.79 |
| the three passes | 0.074 | 0.071 | 0.064 to 0.067 |

Spread: 0.06 to 0.29 before, 0.02 to 0.08 now.

### The sparks
The same barrel by night in one launch, average of `VolumetricMediaEffect`, without / with / without / with:

| 130 ms | 330 ms | 1000 ms | 3500 ms, embers only |
|---|---|---|---|
| 1.056 / 1.056 / 1.146 / 1.068 | 1.342 / 1.342 / 1.340 / 1.350 | 1.876 / 1.866 / 1.858 / 1.865 | 0.032 / 0.032 / 0.032 / 0.032 |

Every launch: exit 0, the journal closed properly, 0 `[Error]`.

## Observations
- The sparks: no cost to be seen. The light in the smoke: at most 0.12 ms.
- The shadow: about 0.1 ms for one explosion. Dear in one case only, eight explosions in full fire: 2.9 ms. Each fire is then a strong lamp too, and each lit pixel asks each lamp
  about the smoke of the eight. A second later the fires are out and the same eight cost 0.7 ms.
- Without any shadow, eight barrels already take a frame of 14 to 20 ms: what is dear is the march of explosions which overlap, not their shadow.
- The figures taken on the desktop in use were the right order of magnitude (2.9 ms for the eight in full fire there too).
- Not run: 1440p; the cases of doc 50 § Cost (five barrels at 20 m, a missile, a grenade); a window.

## References
- Graphics docs 51 and 52 § Cost; item `fire-and-explosion-volumes`.
