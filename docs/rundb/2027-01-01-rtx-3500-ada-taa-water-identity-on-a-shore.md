---
id: 2027-01-01-rtx-3500-ada-taa-water-identity-on-a-shore
title: "The temporal anti-aliasing knows the water, on Windows: the shore and the GPU time"
date: 2027-01-01
kind: ab
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@81bb6fc2b7b874069fcec1c97404e63e9df17dcb
  emeraude-engine: develop@36835f9e90a60d2b0df1759e6b7c41459b8c0b6b (after), develop@17a21ac1 (before)
  emeraude-base: develop@2c016c5ddf1fa344607f54dd01a9382127cbb0ca (after), develop@913009a7 (before)
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: true
supersedes: []
tags: [ab, taa, water, ocean, temporal, gpu-time, windows]
---

# The temporal anti-aliasing knows the water, on Windows: the shore and the GPU time

## Goal

Are the stripes of foam gone on the sand with this driver, and what does the change cost on the GPU?

## Setup

- The shore of `terrain` as in `2027-01-01-rtx-3070-ti-taa-water-identity-on-a-shore` (same options, pose and exposure), window-less 1280 x 720, ray-traced lane. One cache folder per binary.
- The pictures: validation layer inserted, `Core/Video/FrameRateLimit` at 12 then 60 (measured 12.0 / 12.2 / 59.9 / 59.9), 10 bursts of `temporalCapture(4)` per launch, read by eye.
- The GPU time: no validation layer, no frame limit, `Core/Graphics/GPUProfiler/Enabled`, 5 alternated pairs of launches after one uncounted launch per side, a window of 8 s. Before each launch: GPU 0 to 3 %, CPU 1 to 7 % (17 % once, before the "after" of pair 3).

## Results

| Bursts out of 10, by eye | Before | After |
|---|---|---|
| 12 frames per second, white stripes on the sand | 10 | 0 |
| 60 frames per second, a comb or pale patches on the sand | 7 | 0 |
| 12 frames per second, faint pale marks on the sand | hidden under the stripes, if any | 3 |
| 12 frames per second, a comb or a saw edge INSIDE the water | 3 | 5 |

| GPU zone, ms: median of 5 launches | Before | After | Difference |
|---|---|---|---|
| `TAAEffect` | 0.090 (0.089 to 0.091) | 0.098 (0.097 to 0.098) | +0.008 |
| `ScenePass` | 2.193 | 2.191 | -0.002 |
| `WaterPass` | 0.482 (0.474 to 0.511) | 0.511 (0.471 to 0.514) | +0.029, inside the spread |
| `GrabPass` | 0.068 | 0.068 | 0.000 |
| `PostFXChain` | 0.675 (0.668 to 0.701) | 0.701 (0.677 to 0.707) | +0.026, inside the spread |
| `Frame` | 4.916 (4.896 to 4.926) | 4.937 (4.915 to 4.966) | +0.021, inside the spread |

Memory family `FrameTarget`: 115.21 to 118.96 MiB (+3.75), 24 images on both sides.

Every launch: exit 0, 0 `VUID-`, 0 `[Error]`, no shader refused. `liminal`, and `terrain` in Debug: the same, and the picture looks right. `water-world` with its
default options is black on both sides (its sky follows the real time, it was night); with `sky=skybox` it looks right.

Which effect carries the two residuals at 12 frames per second: one launch per case on the "after" build, 10 bursts each, the effect proven off by its zones missing
from `getGPUTimings()`.

| Case | Pale marks on the sand | Comb or saw edge in the water |
|---|---|---|
| Everything on | 4 of 10 | 5 of 10 |
| Temporal anti-aliasing off | 0 of 10 | 0 of 10 (and 0 in about 120 more pictures looked at) |
| Reflections off | 4 of 10 | 5 of 10 |
| Indirect diffuse and ambient occlusion off | 4 of 10 | 5 of 10 |

## Observations

- The combs inside the water exist on both sides, at 12 frames per second only. 5 bursts against 3: the two swells differ and the count is made by eye, so it does
  not say that it got worse. The largest: a saw edge about 80 pixels long, teeth of about 10 pixels, in the 4 pictures of a burst, at the edge of a half-faded foam.
- The pale marks on the sand: with the temporal anti-aliasing off, ONE pale band of sand, 2 to 10 pixels wide, follows the waterline where the water has just left.
  With it on, one sliver stays per former position. The band is in the picture the anti-aliasing receives; why the sand is pale there is not known.
- Case "off" did not photograph the exact moment of the large saw edge. It removes the jitter with the history: it does not tell one from the other.
- `WaterPass` falls around 0.475 or around 0.51 ms on BOTH sides: the swell of the moment, probably.
- Not run: the Intel GPU, the eye in motion, the screen-space lane.

## References

- The temporal anti-aliasing doc, § The WATER is known by what it is.
- `2027-01-01-rtx-3070-ti-taa-water-identity-on-a-shore`, `2027-01-01-apple-m6-taa-water-identity-on-a-shore`.
