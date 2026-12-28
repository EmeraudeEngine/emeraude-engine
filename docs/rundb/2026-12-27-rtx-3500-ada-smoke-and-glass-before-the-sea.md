---
id: 2026-12-27-rtx-3500-ada-smoke-and-glass-before-the-sea
title: A smoke and a glass before the sea, on Windows
date: 2026-12-27
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (vendor 0x10de, device 0x27bb), driver 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@9a58fef5, its data at f10eeb6; two panes and a third under the water added to `water-world` for the test alone
  emeraude-engine: develop@ab7f92a6
  emeraude-base: develop@abb0387
idle: true for the timings (CPU 1 %, GPU 1 % before); false for the pictures (up to three instances at a time)
supersedes: []
tags: [particles, smoke, sea, glass, translucent, grab-pass, windows]
---

# A smoke and a glass before the sea, on Windows

## Goal
Does the new order of the blended objects (graphics doc 59) work on Windows, in both lanes, and what does it cost there?

## Setup
`--window-less`, 1280 × 720. The poses and the panes are the ones of the run `2026-12-27-rtx-3070-ti-smoke-and-glass-before-the-sea`. The first, the sixth and the last of the 12 captures of `city` were looked at.
The timings: screen-space lane, no layer, no vertical synchronization, no frame limit, the pose of the panes, 12 readings of `getGPUTimings()` 0.8 s apart, one launch.

## Results
The build: 0 error, 0 warning, with and without the panes.

The layer loaded in every launch, 0 `VUID-`: `city` in both lanes, `water-world`, `terrain sea=true`, `liminal`, `citadel`, `offscreen-rendering`, `light-and-shadow-debug`, `water-world` with the panes. With the synchronization checks
(`VK_LAYER_VALIDATE_SYNC=1`, listed as active by the layer), the two poses of the panes: 0 `SYNC-HAZARD`. One error line of the audio in `water-world` ("Unable to allocate sources !"), known.

- `city`: the smoke goes on over the sea down to the missile in both lanes, no cut at the horizon.
- The tinted pane shows the sea, its waves and its foam. The clear glass can hardly be told from the sea: a very thin dark line at its edges, on an enlargement.
- The pane under the water is seen from under it.

| GPU, ms, sea and panes | Median | Extremes |
|---|---|---|
| Frame | 4.499 | 4.448 – 4.733 |
| ScenePass | 0.732 | 0.726 – 0.738 |
| GrabPass | 0.068 | 0.068 – 0.069 |
| WaterPass | 0.966 | 0.955 – 0.976 |
| GrabPassOverWater | 0.051 | 0.050 – 0.052 |
| TranslucentGBPass | 0.011 | 0.010 – 0.012 |

## Observations
- The passes cost what they cost on the RTX 3070 Ti. The old order was not timed here.
- The shadow the pane under the water casts in the water has a fine regular pattern of dots, on an enlargement. It is not from the new order: on the RTX 3070 Ti, the picture of the old order from the same pose has it too, in the shadow of the panes in the air
  (0.5 level of deviation from pixel to pixel there; 1.5 with the new order in the shadow of the pane under the water, which is nearer and which the old picture does not have).
- The start pose of `terrain` does not show the sea, and `offscreen-rendering` is nearly black at its own: those two pictures say little.

## References
Graphics doc 59, `docs/subsystems/graphics/59-the-water-and-what-stands-before-it.md`; run `2026-12-27-rtx-3070-ti-smoke-and-glass-before-the-sea`.
