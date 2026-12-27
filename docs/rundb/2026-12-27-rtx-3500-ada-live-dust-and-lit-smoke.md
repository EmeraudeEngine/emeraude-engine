---
id: 2026-12-27-rtx-3500-ada-live-dust-and-lit-smoke
title: The live dust of the filmed explosions and the lit smoke of particles on Windows
date: 2026-12-27
kind: validation
machines:
  - hardware: "Intel i7-13850HX, 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "NVIDIA 621.47, Vulkan 1.4.357"
build: Release (and Debug, compiled only)
heads:
  projet-alpha: main@51670d07, its data at f10eeb6
  emeraude-engine: develop@90846a59
  emeraude-base: develop@be18a82
idle: true for the times (CPU 5 %, GPU 1 % before); up to three instances at once for the pictures
supersedes: []
tags: [explosion, film, dust, particles, smoke, fog, validation]
---

# The live dust and the lit smoke, on Windows

## Goal
Do the ring of dust marched live and the lit smoke of particles hold on Windows, and what does the dust cost there?

## Setup
- `--window-less`, 1280 × 720, `--disable-cef`, a settings copy with the temporal anti-aliasing on for the pictures.
- Dust: `city`, the clock set to noon and frozen, exposure pinned, `Combustion/VolumeCount` 0 and 32, an explosion of 4 m held at 700 ms, seen from 5, 13 and 22 m up.
- Cost: no layer, no vertical synchronization, no limit, the anti-aliasing off, screen-space lane, `VolumeCount` 0, held at 1100 ms, the GPU loaded for 8 s, the median of 16 readings, one launch. One explosion at 18 m; eight at x 15 / 21 / 27 / 33 and z −18 / −23,
  the camera at (24, 4, 0). The evening hour of the demo.

## Results
- Build: Release and Debug, 0 error, 0 warning. The layer loaded in every picture run: 0 `VUID-`, 0 `[Error]`, exit 0.
- **Dust**: a full ring around the smoke from the three heights, no flat line, no hard cut, the place and the shape of the volume's. Mean of the picture, films / volumes: 28.9 / 29.1, 26.3 / 26.8, 21.6 / 22.0. No green or magenta pixel; a median test
  flags 68 to 80 pixels a picture, as many with the volumes, those read are sparks.
- **Lit smoke**, `light-and-shadow-debug particles=smoke`, both lanes: lit, no black part before the sky, white to cream. **It is cut along the silhouette of the box behind it**: the slots switched off one after the other (screen-space), `Fog` alone removes the
  edge.
- `particles=cutout`, ray-traced: the bands level from one ring to the next. Small light and dark dots on the grey bands, thin broken outlines on the topmost rings.
- `city`, ray-traced, in the evening: the trail of a missile pink before the sky, white near the engine, no line along the silhouettes; a smoke grenade without a black part, seen from far.

| Explosions | `full` | `reduced` | `reflected` | Sum | `Frame` |
|---|---|---|---|---|---|
| 0 | none | none | none | 0 | 4.14 |
| 1 | 0.093 | 0.089 | 0.111 | 0.29 | 4.49 |
| 8 | 0.408 | 0.379 | 0.299 | 1.09 | 5.65 |

## Observations
- The cut of the smoke is the fog laid at the depth of the surface behind: item `blended-sprites-take-the-fog-behind-them`. The pictures of the first validation, on an RTX 3070 Ti, held it too and were passed: a lit smoke is to be looked at before an edge, with the
  fog on.
- The dots of the cut-out rings were not investigated; such a sprite tells the temporal anti-aliasing no motion (item `particles-and-translucents-report-no-motion`).
- The sums are not to be compared with those of the RTX 3070 Ti: other distances.

## References
Graphics docs 55 and 57. Runs `2026-12-27-rtx-3070-ti-live-dust-of-the-films`, `2026-12-27-rtx-3070-ti-lit-particle-smoke`.
