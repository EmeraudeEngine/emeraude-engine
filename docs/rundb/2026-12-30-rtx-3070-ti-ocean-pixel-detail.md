---
id: 2026-12-30-rtx-3070-ti-ocean-pixel-detail
title: The ocean's pixel detail (pixelDetailTexels 2 against 8) and a ripple map — validation and cost
date: 2026-12-30
kind: ab
machines:
  - hardware: "Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@5bde4da3 + the working tree of the wetness lot
  emeraude-engine: develop@29017065 + the working tree of the wetness lot
  emeraude-base: develop@c0fe35c
  projet-alpha.data: main@e3df506 + the working tree of the wetness lot
idle: true
supersedes: []
tags: [ab, validation, ocean, water, cost]
---

# The ocean's pixel detail (pixelDetailTexels 2 against 8) and a ripple map — validation and cost

## Goal

`OceanSurfaceParameters::pixelDetailTexels` (engine `0b366df1`, graphics doc `44-the-oceans-sheltered-water.md`
§ 2a) keeps the waves of a cascade farther in the picture. The testbed's seas run at 8 and lost the ripple map of
their material the same day. Do they draw without a validation error, and what do 8 and the ripple map cost?

## Setup

- The testbed's `water-world`, window-less (1280 × 720), its own configuration, cache and CEF folders, a frozen copy
  of the binary. The series ran from 23:53 on 2026-12-29 to 00:15 on 2026-12-30, local time.
- Validation: `VK_LAYER_KHRONOS_validation` (its insertion read in the loader's trace), four pictures a launch; once
  with the demo's defaults (the physical sky at the real time: night), once with `sky=skybox`.
- Cost: WITHOUT the validation layer, `Core/Graphics/GPUProfiler/Enabled` in the settings copy,
  `--demo-options sky=skybox,sea-detail=<2|8>,ripple-map=<false|true>`, three launches of each side alternated. Free
  fly over the first place along +X of the start whose ground lies 3 m under the sea (x 250, z 0), looking along +X:
  "low" the eye 2 m above the level at rest, "high" 40 m above it looking 150 m ahead. Per pose three windows of 8 s
  (frames from `getFrameDiagnostics().renderedFrame`), the scene pass from `getGPUTimings()` cleared at the pose.
  No other instance, no build; a desktop and a chat application open.

## Results

- Validation, the defaults at night: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed; the four
  pictures are black (mean 0.0 of 255, brightest pixel 10).
- Validation, `sky=skybox`: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed; pictures of mean
  114.6 to 114.9 of 255.
- Cost, every launch exit 0, 0 `[Error]`:

| Side | low: frames per second (three launches), median | low: scene pass ms | high: frames per second, median | high: scene pass ms |
|---|---|---|---|---|
| detail 2, no ripple map | 236.2, 239.0, 240.1 → 239.0 | 0.502, 0.507, 0.502 | 215.7, 217.8, 218.8 → 217.8 | 0.566, 0.561, 0.566 |
| detail 8, no ripple map (the demo's default) | 239.4, 238.8, 239.6 → 239.4 | 0.506, 0.505, 0.501 | 219.1, 217.4, 219.2 → 219.1 | 0.563, 0.561, 0.566 |
| detail 2, with the ripple map (the sea of before) | 235.5, 234.9, 235.7 → 235.5 | 0.507, 0.508, 0.502 | 215.1, 214.7, 215.0 → 215.0 | 0.562, 0.562, 0.567 |

## Observations

- 2 against 8 is inside the spread of one side on both poses: no cost measured.
- The ripple map costs 1.3 to 1.5 % of the frames and nothing in the scene pass: the sea is not timed in that zone
  (not searched in which one).
- A first cost series was run with the demo's default sky, at night: its pictures were black, so the poses could
  not be checked by eye (the first pose stood inside the island's ground). It was stopped after two launches and
  thrown away; the poses of the series above were looked at.
- The first launch of a side is the slowest on the first side only (236.2): the warm-up of the series.
- 1280 × 720 only. Not run on macOS, Windows, AMD.

## References

- `docs/subsystems/graphics/44-the-oceans-sheltered-water.md` § 2a; the testbed's builtin docs of `water-world` and
  `terrain`.
