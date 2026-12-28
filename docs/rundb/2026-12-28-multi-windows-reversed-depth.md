---
id: 2026-12-28-multi-windows-reversed-depth
title: The reversed depth, the reflection at the edge of the screen and the lamps on the distant trees, on Windows, NVIDIA and Intel
date: 2026-12-28
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB and Intel UHD Graphics (Raptor Lake-S)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver version 621.47, Vulkan 1.4.357; 'Intel(R) RaptorLake-S Mobile Graphics Controller', driver version 101.7095, Vulkan 1.4.323"
build: Release (Debug compiled, not run)
heads:
  projet-alpha: before = main@93640271, after = main@4e871bbd
  emeraude-engine: before = develop@ac66b091, after = develop@fea7345e then develop@b8f4e78f
  emeraude-base: develop@cde7bc5
idle: true
supersedes: []
tags: [validation, depth, reflections, imposters, lamps, performance, windows, intel]
---

# The reversed depth, the reflections and the lamps, on Windows

## Goal

The checks of [the reversed depth](2026-12-27-rtx-3070-ti-reversed-depth.md), of [the reflections](2026-12-28-rtx-3070-ti-reflections-at-the-edge-of-the-screen.md) and of [the lamps](2026-12-28-rtx-3070-ti-lamps-on-the-imposters.md) with MSVC, on
an NVIDIA and on an Intel GPU.

## Setup

`--window-less`, 1280 x 720, the scenes of the three runs. The cost: no layer, no vertical synchronization, no frame limit, quality factor forced to 1, start pose, five alternated launches a side, each one the median of 9 s (16 s on Intel).

## Results

Release and Debug: 0 error, 0 warning. The layer loaded in every picture run: 0 `VUID-`.

**`depth-precision`**, three launches on each GPU, six times the same table: 0.0 % of wrong pixels, but 0.2 % at 1 m for the gaps of 10 m and of 1 mm.

**The sun drawn forward against the resolved one**, `terrain`, paused, pixels beyond 8 levels, f/8 1/250 s ISO 100: with the imposters 63 773 before, 13 214 and 13 472 after (Intel 13 090); without them 3 720 after. Without the shadow maps, with the
imposters, five times fewer at ISO 800. The run on the RTX 3070 Ti (1 900) was taken WITHOUT the imposters (`imposters=false`), which its file does not say.

**The offset of the cascades**, the open floor divided by the same picture without shadow maps: `reflexion-debug` 0.89 before, 0.98 after; `light-and-shadow-debug` 0.94 to 0.96 before, 0.99 after; the same on both GPUs.

**Looked at**: six scenes on NVIDIA (ray-traced lane), seven on Intel: nothing wrong but the mirror sphere on fea7345e; whole on b8f4e78f, on both GPUs, with `PixelDoubling` off and on. `collision-debug`: the same body under each of 15 clicks.

**Four glTF lamps on the imposters**, resolved against forward, NVIDIA:

| | Whole light | Difference per pixel, median | the worst tenth, from | Pixels beyond 8 levels |
|---|---:|---:|---:|---:|
| Before (ac66b091) | 1.0005 | 10.2 % | 97.9 % | 22 168 |
| After (b8f4e78f) | 1.0133 | 0.45 % | 7.9 % | 3 725 |

**Cost of the reversed depth alone** (ac66b091 against fea7345e), median [extremes]:

| | Before | After |
|---|---:|---:|
| `terrain`, NVIDIA, ray traced, images per second | 66.7 [66.3-67.5] | 65.7 [63.5-66.4] |
| its sun's shadow map, ms | 6.212 [6.130-6.286] | 6.406 [6.317-6.470] |
| `sponza`, NVIDIA, ray traced, images per second | 65.2 [62.6-67.1] | 66.1 [65.0-66.9] |
| its `RTREffect/trace`, ms | 0.952 [0.936-0.980] | 0.956 [0.945-0.972] |
| `sponza`, Intel, screen space, images per second | 7.08 [7.06-7.09] | 6.88 [6.83-6.89] |
| its `Frame`, ms | 112.0 [111.8-112.8] | 116.3 [116.2-116.6] |
| its `SSAOEffect/trace`, ms | 1.871 [1.869-1.873] | 2.432 [2.428-2.436] |
| its `SSGIEffect/internal`, ms | 32.19 [32.07-32.30] | 35.35 [35.11-35.40] |
| its `SSREffect/trace`, ms | 12.96 [12.93-12.99] | 12.84 [12.81-12.86] |

## Observations

- **The SSGI is slower on the Intel GPU too** (+9.8 %), with the same work as before: the loss found on the Apple M6 is not Apple's alone. The SSAO's (+30 %) is work added by the lot (four texels and one more reconstruction per sample).
- The 0.14 ms of the reflections of `sponza`, seen on the RTX 3070 Ti, are not there on this NVIDIA GPU.
- What is left between the forward and the resolved sun is the forward pass on the imposters, a known gap ([graphics doc 56](../subsystems/graphics/56-deferred-directional-lights.md)).

## References

- Item `screen-space-effects-slower-with-the-reversed-depth-on-apple`, closed by [the 16-bit copy](2026-12-28-multi-ssgi-depth-formats.md); [graphics doc 60](../subsystems/graphics/60-the-reversed-depth-of-the-views.md).
