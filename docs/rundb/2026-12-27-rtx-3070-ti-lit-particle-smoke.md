---
id: 2026-12-27-rtx-3070-ti-lit-particle-smoke
title: The smoke of particles lit by the scene, validation and cost
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, kernel 7.2.9"
    driver: "NVIDIA (620.70.10), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@f0269354 + this lot; "before" is main@f0269354
  emeraude-engine: develop@159a7815 + this lot and the live dust of the films; "before" is develop@159a7815. The validation series ran on develop@3256d626 + the same lots (two commits of documentation behind)
  emeraude-base: develop@be18a82
idle: true for the times (load average 1.6, no other instance, no build)
supersedes: []
tags: [particles, sprite, smoke, lighting, taa, cost, ab]
---

# The smoke of particles, lit

## Goal
A blended, instanced sprite can be lit (graphics doc 57). Is it valid in every scene which draws particles, and what does it cost?

## Setup
- `--window-less` (1280 × 720), `--disable-cef`, a settings copy, the anti-aliasing on. The store's `smoke_001` is lit for the new version (`"Lit": true`), lit by itself for "before".
- Times: `city`, `revenants=0`, a smoke grenade which bursts in the street, seen from beside it, vertical synchronization off, no frame limit, the GPU profiler on. Each figure is the median of 16 readings, one launch of a side and of a lane.

## Results

### Validation
The validation layer loaded and proven, 0 `VUID-`, exit 0 in each: `particles` (both lanes), `light-and-shadow-debug particles=smoke` and `particles=cutout` (both lanes), a missile in `city` (both lanes), a smoke grenade, `game-logic` with its
sprite fire (ray-traced), `forest` (ray-traced), `water-world`, `citadel`, `lighten-marbles` and the beams (screen-space). `[Error]`: 0, but 2 in `water-world`, "Unable to allocate sources !", of its ambience, there before.

### The cost, milliseconds

| Lane, view | `Frame` | `ScenePass` | `Combine` | `TAAEffect` |
|---|---|---|---|---|
| Screen-space, no smoke, before → new | 5.33 → 5.34 | 1.98 → 2.00 | 0.028 → 0.028 | 0.089 → 0.090 |
| Screen-space, smoke, before → new | 5.41 → 5.36 | 2.02 → 2.02 | 0.029 → 0.028 | 0.114 → 0.090 |
| Ray-traced, no smoke, before → new | 7.54 → 7.47 | 1.99 → 1.99 | 0.028 → 0.028 | 0.089 → 0.089 |
| Ray-traced, smoke, before → new | 7.69 → 7.63 | 2.04 → 2.01 | 0.028 → 0.028 | 0.089 → 0.089 |

The `Frame` with the smoke: 0.05 and 0.06 ms less than before, no more than the 0.01 to 0.07 between the two versions without it. No cost seen.

## Observations
- The lit smoke is very white and flat in full sun: each particle is lit as a flat card turned to the eye. The softer light of the two other engines stays to be chosen (item `compute-shader-particle-system`).

## References
- Graphics doc 57; projet-alpha, builtin doc 29 § `light-and-shadow-debug particles=…`.
- Not run: macOS, Windows, AMD.
