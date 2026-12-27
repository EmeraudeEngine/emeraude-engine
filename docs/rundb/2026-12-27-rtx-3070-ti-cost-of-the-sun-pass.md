---
id: 2026-12-27-rtx-3070-ti-cost-of-the-sun-pass
title: What the sun's forward pass costs, and how much of it a deferred sun could give back - sponza, citadel, city, terrain
date: 2026-12-27
kind: measurement
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads (36 MB of L3), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@a09d5909
  emeraude-engine: develop@8f7859f7 (built from the same sources, only documentation was committed since)
  emeraude-base: develop@be18a82
idle: true (the desktop session open, no build, no other instance; load average 1.4)
supersedes: []
tags: [performance, gpu, deferred, directional-light, shadows, render-thread]
---

# What the sun's forward pass costs

## Goal

An opaque batch is drawn twice: ambient, then sun. Before writing the sun in the deferred resolve (item `mrt-single-pass-deferred`): what does the second pass cost on four ordinary scenes,
and how many batches could do without it?

## Setup

- `--window-less` (1280×720), ray-traced lane, no layer, no frame limit, the GPU profiler on, the launch pose, the camera still, perceptual quality factor held at 1. `terrain
  day-duration=100000,start-phase=25`, `city revenants=0`, the two others with their defaults.
- One launch per scene, the states switched live by the console, three windows of each, in one order then in the other (5 s per window on `sponza`, 2.2 s on `citadel`, 1.6 s on the others).
- The sun: `DirectionalLight.setEnabled()`. Its shadow lookups: `setShadowMapsEnabled(0)`.
- The batches a resolve can shade: one unshadowed lamp made to reach everything (`setRadius(0)`), forward (`setDeferredPunctualLights(0)`) then resolved. What `ScenePass` still pays for the
  lamp when it is resolved is the batches whose material is not eligible.

## Results

`ScenePass`, ms, median (extremes):

| | sponza | citadel | city | terrain |
|---|---|---|---|---|
| with the sun | 4.99 (4.94 - 5.01) | 3.15 (3.07 - 3.16) | 4.09 (4.01 - 4.09) | 9.15 (9.12 - 9.19) |
| without the sun | 2.36 (2.35 - 2.39) | 2.11 (2.09 - 2.12) | 1.54 (1.53 - 1.55) | 2.98 (2.96 - 3.01) |
| **the sun's pass** | **2.63** | **1.03** | **2.55** | **6.17** |
| of which the shadow lookups | 0.87 | not separable (lamps with shadows too) | 0.59 | 1.66 |
| images per second, with the sun | 50.8 | 95.0 to 103.9 | 77.2 | 51.9 |
| share of the image | 13 % | 10 % | 20 % | 32 % |

The unshadowed lamp over the whole scene, `ScenePass`, ms: all the lamps forward, the same with it, the same with it resolved, and the usual state without it:

| | forward | forward + lamp | resolved + lamp | usual state |
|---|---|---|---|---|
| sponza | 35.01 | 36.72 | 4.95 | 4.99 |
| citadel (another launch) | 4.58 | 4.80 | 3.49 | 3.54 |
| city | 4.88 | 5.92 | 4.08 | 4.09 |

Resolved, the lamp costs `ScenePass` nothing: at these poses every batch which counts has an eligible material. `terrain` has no lamp.

Rendering thread, ms of processor per image, without any shadow map, with the sun then without: `sponza` 1.06 and 0.70, `city` 1.51 and 0.90, `terrain` 6.51 and 1.72.

## Observations

- A resolve still has to look the shadow up, once per visible pixel. The forward pass does it at least once for each of them: the third line of the table bounds that cost. A deferred sun
  would then give back 1.7 to 2.6 ms on `sponza`, 1.9 to 2.5 on `city`, 4.5 to 6.2 on `terrain`, 1.0 at most on `citadel`. An estimate, not a measurement.
- ⚠️ On `terrain` a part of it is out of reach as things stand: the light of an imposter reads the agreement of its normals and the relief of its card (graphics doc 24-15e), which the
  G-buffer does not hold. Its share was not separated.
- ⚠️ The images per second without the sun are not what a deferred sun would give: its shadow maps are not drawn either then.
- `terrain` draws 3120 batches (58 397 instances) in the view, 3110 of them in the line LOD 3 of `getRenderStatistics()`; its rendering thread alternates two pipelines per batch and binds everything again each time. Without
  the sun it takes about a quarter of the time.
- 1280×720 only. A larger picture changes the shares: the geometry stays, the fill and the ray tracing grow.

## References

- Item `mrt-single-pass-deferred`; graphics doc 38; run `2026-12-25-rtx-3070-ti-terrain-render-and-logic-threads`.
