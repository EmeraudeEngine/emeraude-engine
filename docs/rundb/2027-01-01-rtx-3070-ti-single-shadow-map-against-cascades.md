---
id: 2027-01-01-rtx-3070-ti-single-shadow-map-against-cascades
title: "Low tilted tiles under the sun: one shadow map against four cascades"
date: 2027-01-01
kind: ab
machines:
  - hardware: "Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, kernel 7.2.9"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  projet-alpha: main@631172a82849119c7bd616e8074e4bddd9d0e065 (before), the same with the cascaded sun of the four control demos (after)
  emeraude-engine: develop@88e8be25b53cd9f526a2e0304361bf10588534c5
  emeraude-base: develop@2c016c5ddf1fa344607f54dd01a9382127cbb0ca
idle: false
supersedes: []
tags: [ab, shadows, cascades, gpu-time, memory]
---

# Low tilted tiles under the sun: one shadow map against four cascades

## Goal

Which term draws the blots with streaks on the tiles of `animation-debug model=uneven-ground`, and the regular marks on its flat
ground? What does the remedy cost?

## Setup

- Window-less 1280 x 720, ray-traced lane, `PCFSamples` 4, exposure f/8, 1/125 s, ISO 100. `Act.freeFly(true)`, the eye at (3.6, 1.5, 1.6) then
  (3.6, 0.2, 2.6), looking at (3.6, 0.1, 0).
- The term: one instance, effects switched off one after the other (cumulative): contact shadows, ambient occlusion, indirect diffuse,
  reflections, then `setShadowMapsEnabled(false)`. Validation layer on.
- The fineness: a temporary switch in the demo gave its sun four kinds of maps, one launch each. Validation layer on.
- The cost: no validation layer, `Core/Graphics/GPUProfiler/Enabled`, the demo's own camera, a window of 12 s after 4 s. Two launches before, ONE after:
  the second was refused, another instance had started. An indication, not a stable measurement.

## Results

- The blots and the marks stay with every effect off, and disappear with the shadow maps.

| The sun's maps | Texel | Tiles | Flat ground, contrast x 6 |
|---|---:|---|---|
| one map 2048, half-extent 50 m | 4.9 cm | blots and streaks | regular marks |
| one map 2048, half-extent 12 m | 1.2 cm | whole shadows, scalloped edges | none |
| one map 8192, half-extent 50 m | 1.2 cm | whole shadows, scalloped edges | none |
| four cascades 2048, lambda 0.8, over 50 m | varies | whole shadows, soft regular edges | none |

| GPU zone, ms, average | Before, launch 1 | Before, launch 2 | After |
|---|---:|---:|---:|
| the sun's maps | 0.028 | 0.030 | 0.168 (0.074 + 0.054 + 0.029 + 0.012) |
| `DeferredLights` | 0.133 | 0.137 | 0.160 |
| `Frame` | 2.263 | 2.366 | 2.360 |
| `ShadowMap` memory, MiB | 16 | 16 | 64 |

- Seven scenes of the four demos that share this sun (`animation-debug`, `constraint-debug`, `physics-joint-debug`, `ragdoll-debug`), before and after:
  same framing, shadows whole, 0 `VUID-`, 0 error, exit 0.

## Observations

- The texel decides, not the number of maps: 12 m at 2048 and 50 m at 8192 draw the same tiles.
- The joints between some tiles keep notches of one or two pixels with the cascades. Not investigated.
- Not run on macOS nor on Windows.

## References

- `docs/shadow-mapping.md` § What a single map cannot draw.
- Runs `2026-12-30-apple-m6-layered-normal-maps-and-held-axis-validation` (the first report) and
  `2026-12-30-multi-layered-relief-as-geometry-on-macos-and-windows` (another observation, now the item `hard-dark-patches-on-terrain-relief-at-noon`).
