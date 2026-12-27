---
id: 2026-12-27-rtx-3070-ti-smoke-and-glass-before-the-sea
title: A smoke and a glass before the sea, old and new order of the blended objects, picture and cost, RTX 3070 Ti
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@d4318399, with two panes added to `water-world` for the test alone where they are named
  emeraude-engine: develop@fffb4414 ("before"), the same with the new order, uncommitted at the time of the run ("after")
  emeraude-base: develop@be18a82
idle: true for the timings (no build, no other instance); false for the pictures
supersedes: []
tags: [particles, smoke, sea, glass, translucent, grab-pass]
---

# A smoke and a glass before the sea

## Goal
Is a smoke seen before the sea, and the sea through a glass? What does the new order cost?

## Setup
Release, `--window-less`, 1280 × 720, a settings copy.

- **The smoke**: `city revenants=0`, the clock at noon and stopped, free fly at (24, 120, 0) looking at (24, 114, −400), f/16, 1/250 s, ISO 100, no temporal anti-aliasing; a missile fired, 12 consecutive captures from 2.5 s after it.
- **The panes**: `water-world`, free fly at (0, 10, 0) looking at (0, 9.6, −4). Two panes of 1.2 × 1.8 m at 4 m: a tinted one (opacity 0.5) and a clear glass (transmission 1, index 1.01). A third, tinted and flat, 1.5 m under the water, for the "after" alone.
- **Under the water**: the same scene from (0, −3, 0), looking up, ray-traced lane.
- **Timings**: `water-world`, the pose of the panes, no vertical synchronization, no frame limit, no validation layer, screen-space lane; the median of 12 readings of `getGPUTimings()` 0.8 s apart, two launches of each, alternated.

## Results
- `city`, before: the smoke is cut straight at the horizon of the sea and nothing of it is seen on the water. After: it goes on over the sea, down to the missile.
- The panes, before: the bed of the sea is seen through both, without the water. After: the sea through both; the clear glass can no longer be told from the picture around it.
- The pane under the water is seen through the surface from above, and directly from under the water. Seen from under the water, a pane in the air is seen through the surface, as before.

| GPU, ms | Before | After |
|---|---|---|
| Sea alone: the frame | 4.415, 4.426 | 4.441, 4.436 |
| — the sea | 0.951, 0.950 | 0.946, 0.947 |
| Sea and panes: the frame | 4.463, 4.491 | 4.620, 4.615 |
| — the sea (before: with the glass) | 0.898, 0.901 | 0.958, 0.958 |
| — the second copy | none | 0.072, 0.071 |
| — the glass | | 0.013, 0.013 |

`light-and-shadow-debug`, without water, one capture of two launches of each side: 0.06 to 0.09 level of mean difference across the two binaries, 0.07 to 0.11 between two launches of one.

The layer loaded, 0 `VUID-`: `water-world` in both lanes, from above and from under the water; `city` (screen-space lane), `citadel`, `liminal`, `reflexion-debug` (ray-traced lane). With the synchronization checks (`VK_LAYER_VALIDATE_SYNC=1`), `water-world` with
the panes: 0 `SYNC-HAZARD`. `water-world` with the post-processing switched off for the test (the direct path): 0 `VUID-`.
On engine develop f846d5da, projet-alpha main 9a58fef5 and base develop abb0387 with the final code: `city` with a missile (ray-traced lane), `water-world`, `terrain sea=true`, `offscreen-rendering`: 0 `VUID-`.

## Observations
- Sea and panes: + 0.14 ms on the frame. The second copy makes half of it; the rest is the sea, now drawn behind the panes too.
- The sea alone: + 0.01 to 0.03 ms on the frame, inside the spread of the readings (4.34 to 4.53).
- `water-world` ends with two error lines of the audio ("Unable to allocate sources !"), there before the change.

## References
Graphics doc 59, `docs/subsystems/graphics/59-the-water-and-what-stands-before-it.md`.
