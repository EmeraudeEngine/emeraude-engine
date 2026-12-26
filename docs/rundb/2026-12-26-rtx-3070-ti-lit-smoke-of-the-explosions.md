---
id: 2026-12-26-rtx-3070-ti-lit-smoke-of-the-explosions
title: The lit smoke of an explosion by day and by night, three values of its constant, before and after, RTX 3070 Ti
date: 2026-12-26
kind: ab
machines:
  - hardware: "Desktop, Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (+ Intel UHD 770)"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA GeForce RTX 3070 Ti', driver 'NVIDIA' (620.70.10), Vulkan 1.4.357"
build: Release (and a clang ASan + UBSan tree for the last series)
heads:
  projet-alpha: main@59b6496a
  emeraude-engine: develop@8d8533f5 with the working tree of the lit smoke; "before" is the build of the same evening without it
  emeraude-base: develop@1026c92
idle: false (the desktop's applications open, some runs beside a static analysis: the times are an order of magnitude, never a reference)
supersedes: []
tags: [explosion, smoke, volumetric, lighting, ab]
---

# The lit smoke of an explosion

## Goal
Which constant keeps the look the owner accepted by day and gives the one of the filmed mock-up by night? What do the grids of light cost? Is the change free
of validation errors and of memory errors?

## Setup
- `--window-less` (1280 x 720), `--disable-cef --disable-audio`, a settings copy (60 images/s at most, GPU profiler on for the times), `city`, `revenants=0`.
- The clock of the sky stopped at 0.5 (sun at 15.8 degrees), then at 0 (sun at -62.5). Exposure pinned: f/8, 1/250 s, ISO 100 by day; f/2.8, 1/30 s, ISO 3600 by night.
- `BlastVolume.detonate(day, 24, 0.5, -20, barrel, 4, 0, 7)`, `hold` at an age, `screenshot()`. By night also a barrel at 21.5, 0.5, -15, beside a street lamp.
- The three values of `EmSmokeGain`: the same build, only that number changed in the text of its shaders.

## Results
Luminance of the picture by day, linear, new over old, in four zones:

| Zone, at 570 / 1000 ms | 1.6 (the mock-up) | 2.8 (kept) | 4.0 |
|---|---|---|---|
| heart of the smoke | 0.42 / 0.43 | 0.72 / 0.75 | 1.02 / 1.09 |
| top of the smoke | 0.74 / 0.68 | 0.98 / 0.95 | 1.19 / 1.21 |
| dust, left | 0.62 / 0.68 | 0.99 / 1.11 | 1.29 / 1.53 |
| dust, front | 0.69 / 0.76 | 1.21 / 1.23 | 1.71 / 1.75 |

`VolumetricMediaEffect`, average, milliseconds, one launch each (at 1.6; the constant changes no work):

| | 130 ms | 570 ms | 1000 ms | 2000 ms |
|---|---|---|---|---|
| by day, before | 1.651 | 1.112 | 1.222 | 1.397 |
| by day, after (of which the three compute passes) | 1.749 (0.072) | 1.244 (0.067) | 1.383 (0.064) | 1.516 (0.054) |
| by night, before | 0.976 | 0.864 | 1.004 | 1.174 |
| by night, after (of which the three compute passes) | 1.304 (0.098) | 1.107 (0.094) | 1.237 (0.089) | 1.324 (0.070) |

- GPU memory, `getGPUMemory`, `game-logic`: family `EffectTarget` 66 images and 102.92 MiB before, 70 and 106.44 MiB after. The other families alike.
- `VUID-` with the layer proven loaded: 0, ray-traced and screen-space lanes: two explosions 12 m apart, a facade, 33 explosions at once, an explosion in motion until
  it removes itself; a flame alone (`game-logic`).
- A film of 270 images by night, without the layer: the longest image 18.0 ms, 16.4 on average, at 60 images/s at most.
- ASan + UBSan (clang): 40 explosions by night, then a change of scene while they burn: 0 report.

## Observations
- One constant for the sun and the lamps: the look accepted by day and the one of the mock-up do not ask for the same value (2.8 against 1.6). The day decided.
- By night, before, the smoke was black: it hid what stood behind it and nothing lit it.
- The fine weave of the march was there before; a lit smoke makes it easier to see by night.
- The times must be taken again on a machine at rest.

## References
- `docs/subsystems/graphics/52-the-lit-smoke-of-an-explosion.md`, item `fire-and-explosion-volumes`, lot 6.
