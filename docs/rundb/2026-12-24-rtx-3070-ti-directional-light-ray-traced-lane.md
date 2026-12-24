---
id: 2026-12-24-rtx-3070-ti-directional-light-ray-traced-lane
title: One uniform block for every directional light - the ray-traced lane, with and without shadow maps
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@26af2983 (before), develop@133928ab (after)
  emeraude-base: develop@62d4f48
idle: false (test instances of other work ran on the machine; the exposure is pinned)
supersedes: []
tags: [lights, shadows, csm, uniform-buffer, ray-tracing]
---

# One uniform block for every directional light, the ray-traced lane

## Goal

The first run (`2026-12-24-rtx-3070-ti-directional-light-one-uniform-block.md`) measured the screen-space lane only. Does a cascaded
sun without shadow maps light again in the ray-traced lane too, and are the pictures with shadow maps unchanged there?

## Setup

- As the first run (window-less 1280×720, one configuration and cache folder a launch, the validation layer proven loaded, exposure pinned
  at f/16, 1/100 s, ISO 100, the sun switched by `DirectionalLight.setEnabled()`), with `Core/Graphics/PostProcessing/LightingLane` at
  `RayTracing` in the settings copy.
- `light-and-shadow-debug` with `PostProcess.bypassSceneEffects(1)`. `water-world` with its effects active, the shadow maps off at
  launch, the player on a seabed at 3.4 m of depth: the waves move, three captures a state.

## Results

Mean luminance of the lower half of the frame, / 255, sun on / sun off:

| Scene | Shadow maps | Before | After |
|---|---|---|---|
| `light-and-shadow-debug` | on | not run | 169.76 / 64.76 |
| | off | **67.01** / 67.01 | 177.82 / 67.01 |
| `water-world`, from under water | off | **62.41, 65.23, 64.08** / 6.92 | 82.54, 85.81, 85.26 / 6.92 |

0 `VUID-` and exit 0 in every launch.

## Observations

- `light-and-shadow-debug` gives the means of the screen-space lane to the hundredth: with the scene effects bypassed, the lane changes
  nothing of what is measured here.
- `water-world` before: the underwater volume is lit (the effects are active, hence 62 to 65 and not the 2.4 of the bypassed
  screen-space case), the seabed is dark. After: the seabed is lit.

## References

- The change: emeraude-engine `develop@133928ab`. Topic: [`docs/shadow-mapping.md`](../shadow-mapping.md) § *One uniform block for every
  directional light*.
- The first run: [`2026-12-24-rtx-3070-ti-directional-light-one-uniform-block.md`](2026-12-24-rtx-3070-ti-directional-light-one-uniform-block.md).
