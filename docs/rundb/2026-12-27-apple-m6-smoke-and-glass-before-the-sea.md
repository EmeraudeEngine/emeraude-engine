---
id: 2026-12-27-apple-m6-smoke-and-glass-before-the-sea
title: A smoke and a glass before the sea, on macOS
date: 2026-12-27
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@9a58fef5, its data at f10eeb6; two panes and a third under the water added to `water-world` for the test alone
  emeraude-engine: develop@ab7f92a6
  emeraude-base: develop@abb0387
idle: true for the timings (load over one minute 1.35 and 1.53 before the two launches)
supersedes: []
tags: [particles, smoke, sea, glass, translucent, grab-pass, macos]
---

# A smoke and a glass before the sea, on macOS

## Goal
Does the new order of the blended objects (graphics doc 59) work through MoltenVK, and what do its passes cost on that GPU?

## Setup
Screen-space lane, `--window-less`, 1280 × 720, `--disable-cef`. The poses and the panes are the ones of the run `2026-12-27-rtx-3070-ti-smoke-and-glass-before-the-sea`.
- The missile of `city`: no temporal anti-aliasing, 12 consecutive captures; the first and the last were looked at.
- The timings: no layer, no vertical synchronization, no frame limit, the temporal anti-aliasing on, the pose of the panes; 12 readings of `getGPUTimings()` a launch, each the mean of 0.8 s, two launches.

## Results
The build: 0 error, 0 warning, with and without the panes.

The layer loaded in every launch, 0 `VUID-`, 0 error line: `city`, `water-world`, `terrain sea=true`, `liminal`, `citadel`, `offscreen-rendering`, `light-and-shadow-debug`, `water-world` with the panes. With the synchronization checks
(`VK_LAYER_VALIDATE_SYNC=1`, listed as active by the layer), the two poses of the panes: 0 `SYNC-HAZARD`.

- `city`: the smoke goes on over the sea down to the missile, no cut at the horizon.
- The tinted pane shows the waves and the foam through it. The clear glass cannot be told from the sea, but for a very thin dark line along its left edge.
- The pane under the water is seen from under it.

| GPU, ms, sea and panes | First launch | Second launch |
|---|---|---|
| Frame | 12.34 | 12.33 |
| ScenePass | 2.27 | 2.28 |
| GrabPass | 0.037 | 0.035 |
| WaterPass | 2.80 | 2.79 |
| GrabPassOverWater | 0.031 | 0.038 |
| TranslucentGBPass | 0.062 | 0.060 |

## Observations
- The two passes the lot adds or moves (the second copy, the glasses) make 0.1 ms of a frame of 12.3 ms. The old order was not timed at this pose: whether the one LOAD variant changed the cost of the sea is not known.
- The start pose of `terrain` does not show the sea: that picture says nothing of the order.
- Not from this lot: on its first launch, `offscreen-rendering` gave no screenshot 14 s after the load, and answered at once on the second. The engine of before (develop f846d5da) did the same on its own first launch (refused at 19 s, about one
  picture a second, fine at 27 s). It looks like the shaders being built; not proven.

## References
Graphics doc 59, `docs/subsystems/graphics/59-the-water-and-what-stands-before-it.md`; run `2026-12-27-rtx-3070-ti-smoke-and-glass-before-the-sea`.
