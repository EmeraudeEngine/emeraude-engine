---
id: 2026-12-22-rtx-3070-ti-two-pictures-of-one-pause
title: Two pictures of one pause differ by the phase of the temporal anti-aliasing's jitter, and by nothing else
date: 2026-12-22
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@584e54a9
  emeraude-engine: develop@2a51c2d7
  emeraude-base: develop@02a9700
idle: true
supersedes: []
tags: [pause, rendering, taa, jitter, capture, measurement]
---

# Two pictures of one pause

## Goal

On macOS and on Windows, `screenshot()` taken twice in ONE pause of `water-world` differs by 0.1 to 0.27 over 255
(`2026-12-22-apple-m6-…`, `2026-12-22-rtx-3500-ada-paused-engine-draws-on-demand-validation.md`); on Linux, 0.00. Does something
of the scene still move, or is it the phase of the temporal anti-aliasing, as both supposed?

## Setup

- `water-world`, window-less (1280 × 720), a pause, 5 to 7 s of rest, then the captures. One or two instances at a time.
- The temporal anti-aliasing (`Core/Graphics/PostProcessing/TemporalAA/Enabled`) off, this machine's settings, then on, in a
  settings copy. The other machines had it on.
- The gap is the mean absolute difference over 255. The phase is `renderedFrame` (`getFrameDiagnostics()`), read before each
  capture while the engine rests, modulo 8: the length of the projection's Halton (2,3) sequence.

## Results

**Seven `screenshot()` of one pause**, 3.6 s apart, each from rest:

| Temporal anti-aliasing | Same phase | Another phase |
|---|---|---|
| off (no jitter) | 0.003 to 0.005, every pair | |
| on | 0.003 (2 pairs) | 0.087 to 0.149 (19 pairs) |

Off, 0.5 s apart (the engine never rests): 0.003 to 0.004.

**Twenty-five consecutive frames of one pause** (`temporalCapture(25)`), the mean gap by their distance in frames:

| Distance | 1 | 2 | 3 | 4 | 5 | 6 | 7 | **8** | 9 to 15 | **16** | 17 to 23 | **24** |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| on | 0.118 | 0.111 | 0.089 | 0.135 | 0.091 | 0.110 | 0.119 | **0.001** | 0.090 to 0.136 | **0.002** | 0.090 to 0.138 | **0.002** |
| off | 0.001 | 0.001 | 0.001 | 0.001 | 0.001 | 0.001 | 0.001 | 0.002 | 0.002 | 0.002 | 0.002 to 0.003 | 0.003 |

## Observations

- Nothing of the scene moves in a pause. What is left is the temporal anti-aliasing's own cycle: it keeps 10 % of the current
  jittered frame, so a still picture goes through 8 slightly different states, running or paused.
- **A way to compare two captures without that noise**: in a pause, take them at the same `renderedFrame` modulo 8.
- Five launches, exit 0 each. The validation layer was not loaded: nothing here says anything of it.

## References

- `docs/subsystems/source-tree/02-main-components.md` § *Core - Drawing during a pause*.
