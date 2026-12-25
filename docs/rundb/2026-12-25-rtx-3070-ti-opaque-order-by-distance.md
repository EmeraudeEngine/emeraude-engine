---
id: 2026-12-25-rtx-3070-ti-opaque-order-by-distance
title: The opaque draws ordered by distance band before the state
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@407e4be3 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-engine: develop@2f7cd996 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@4dd1a6b
idle: false (no build, no gate and no other test instance during the series; the desktop of the machine was open)
supersedes: []
tags: [draw-order, overdraw, frame-time]
---

# The opaque draws ordered by distance band before the state

## Goal

The same picture of a forest cost 25.9 ms of `ScenePass` in one launch and 36.2 ms in another. Is the order of the opaque draws,
which followed the addresses of the materials and of the geometries, the cause, and what does an order by distance give back?

## Setup

`terrain` (`day-duration=100000,start-phase=25`), ray-traced lane, 2880×1620. ONE launch, the three orders switched live: same
draws, same triangles. By state: pipeline, material, geometry, distance (the former order). By band: pipeline, distance band (two
per doubling), material, geometry, place in the band. Strict: front to back.

## Results

| View | By state | By band, then state | Strictly front to back |
|---|---|---|---|
| Forest, from the ground, `ScenePass` (`Frame`) | 33.3 ms (48.9) | 25.0 ms (40.7) | 24.9 ms (40.6) |
| The same, perceptual quality factor at 0 | 26.6 ms (39.5) | 20.1 ms (33.0) | 20.2 ms (33.2) |
| From 150 m above, `ScenePass` | 29.9 – 30.2 ms | 30.8 ms | 29.4 ms |

`Frame` is the profiler's zone: the shadow maps are outside.

## Observations

- The order was the cause: without a depth pre-pass it decides how many hidden fragments are shaded.
- From above, where little is hidden, the bands cost up to 0.9 ms more than the order by state.
- ⚠️ A GPU time compared between two launches older than this change carries that chance, up to 10 ms on this scene.
- Not run: macOS, Windows, AMD, Intel.

## References

`docs/subsystems/graphics/26-17-multi-draw-indirect-gpu-driven-rendering.md`, `docs/caution-points.md` § *the drawing order followed
memory addresses*.
