---
id: 2027-01-01-apple-m6-taa-water-identity-on-a-shore
title: "The temporal anti-aliasing knows the water, on macOS: the shore and the GPU time"
date: 2027-01-01
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@81bb6fc2b7b874069fcec1c97404e63e9df17dcb
  emeraude-engine: develop@36835f9e90a60d2b0df1759e6b7c41459b8c0b6b (after), develop@22578bf2f96d7123600c8153a7b2b982b3c81f73 (before)
  emeraude-base: develop@2c016c5ddf1fa344607f54dd01a9382127cbb0ca
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: true
supersedes: []
tags: [ab, taa, water, ocean, temporal, gpu-time, moltenvk]
---

# The temporal anti-aliasing knows the water, on macOS: the shore and the GPU time

## Goal

Does the mark "water", kept in the last bit of a 16-bit depth, survive the translation to Metal, and what does the change cost on the GPU?

## Setup

- The shore of `terrain` as in `2027-01-01-rtx-3070-ti-taa-water-identity-on-a-shore` (same options, pose and exposure), window-less 1280 x 720, screen-space lane only.
- The pictures: validation layer inserted, `Core/Video/FrameRateLimit` at 12 then 60, 10 bursts of `temporalCapture(4)` per launch, read by eye.
- The GPU time: no validation layer, no frame limit, `Core/Graphics/GPUProfiler/Enabled`, 5 alternated pairs of launches after one uncounted launch per side, a window of 8 s (about 490 samples), CPU 97 to 99 % idle before each launch.

## Results

| Bursts out of 10, by eye | Before | After |
|---|---|---|
| 12 frames per second, stripes on the sand | 10 | 0 |
| 60 frames per second, clear combs or stripes on the sand | 4 (small marks at the foam's edge in 5 more) | 0 |
| 12 frames per second, a comb INSIDE the water | 2 (and inside a patch of foam in 2 more) | 2 |

| GPU zone, ms: median of 5 launches | Before | After | Difference |
|---|---|---|---|
| `TAAEffect` | 0.222 (0.218 to 0.226) | 0.251 (0.249 to 0.255) | +0.029 |
| `ScenePass` | 4.783 | 4.782 | -0.001 |
| `WaterPass` | 1.519 | 1.515 | -0.004 |
| `GrabPass` | 0.047 | 0.047 | 0.000 |
| `PostFXChain` | 2.006 | 2.015 | +0.009 |
| `Frame` | 13.250 (13.237 to 13.257) | 13.267 (13.251 to 13.318) | +0.017 |

Memory family `FrameTarget`: 114.57 to 118.32 MiB (+3.75), 24 images on both sides.

Every launch: exit 0, 0 `VUID-`, 0 `[Error]`, no shader refused. `liminal`, and `terrain` in Debug: the same, and the picture looks right. `water-world` with its
default options is black on both sides (its sky follows the real time, 19:10 in January); with `sky=skybox` it looks right.

## Observations

- No noise on the water or on the ground: the last bit survives `packHalf2x16` / `unpackHalf2x16` on Metal.
- The combs inside the water are NOT new: the run of the RTX 3070 Ti said they had not been seen before the change; here they exist on both sides, for 2 to 3 pictures. Cause unknown.
- At 12 frames per second, after the change, broken lines one pixel wide, dark red or pale, stay along a former waterline in most of the bursts. Visible enlarged 3 to 4 times, not at normal size. At 60, a faint one in one burst. Cause unknown.
- Two readings of the GPU's load before the launches (82 to 87 %) are stale values of the system's counter: read again every second with nothing running, it gives 95 then 0.
- Not run: the eye in motion, `forest`, the count of the rejected pixels.

## References

- The temporal anti-aliasing doc, § The WATER is known by what it is.
- `2027-01-01-rtx-3070-ti-taa-water-identity-on-a-shore`.
