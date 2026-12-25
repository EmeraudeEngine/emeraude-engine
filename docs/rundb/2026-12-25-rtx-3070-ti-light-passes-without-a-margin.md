---
id: 2026-12-25-rtx-3070-ti-light-passes-without-a-margin
title: The forward light passes without their depth margin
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
tags: [lighting, depth, foliage]
---

# The forward light passes without their depth margin

## Goal

How many times a far tree counts the sun, whether removing the slope bias of the light passes brings it to once, and whether a surface loses
its light without that margin.

## Setup

- **Trees**: `terrain` with `day-duration=100000,start-phase=25`, `imposters=false` then `true`, `--window-less` (1280×720), ray-traced lane, exposure pinned
  at f/16, 1/125 s, ISO 100, from the altitude 460 m. A trial build whose sun gives the SAME value (0.1) to every surface it reaches: what a
  pixel holds is the number of times it was lit. The bias at −1, then at 0.
- **Lamps**: `sponza`, the sun switched off, its 22 lamps alone, exposure f/2.8, 1/30 s, ISO 100, the forward passes then the deferred resolve in
  one launch. The build of before and the build of the lot.

## Results

The constant light on the pixels of the trees, mean by band of the picture (0.10 = lit once; the median between brackets):

| Band, from the top | Meshes, margin of −1 | Meshes, no margin | Imposters |
|---|---|---|---|
| 30-36 % (beyond 2 km) | 0.461 | 0.135 (0.105) | 0.104 |
| 36-45 % | 0.558 | 0.163 (0.109) | 0.105 |
| 45-60 % | 0.364 | 0.114 (0.103) | not kept |
| 60-80 % | 0.308 | 0.107 (0.103) | not kept |
| 80-100 % | 0.268 | 0.105 (0.103) | not kept |

No pixel lost its light (0.0000 %).

The lamps of `sponza`, forward against the deferred resolve (mean level of the picture 114.1 on both sides):

| | Before | The lot |
|---|---|---|
| Pixels more than 32 levels apart | 0.020 % | 0.017 % |
| Energy, resolve / forward | 0.9971 | 0.9975 |
| Light missing: forward under half of the resolve, on lit pixels | 0.0014 % | 0.0026 % |

The validation layer, proven loaded, Release, `--window-less`: `terrain`, `sponza`, `water-world`, `forest`, `animation-debug`, `city`, `sprite`, `relief`
(ray-traced lane) and `light-and-shadow-debug` (screen-space lane): 0 `VUID-`, exit 0 on the nine.

Light missing in speckles, `city` at night (the car, the street lamps), ISO 3200: pixels under 40 % of the median of their 5×5 block, on the lit part of the
picture, 0.271 % for the lot against 0.267 % before.

## Observations

- With the margin a far tree counted the sun 4.5 to 5.5 times; its imposter, one card, once. The imposters had been blamed for it.
- What is left beyond 2 km is the equality of depths: item `reversed-z-depth`.
- ⚠️ A first series of `sponza` at ISO 3200 was discarded: the picture was saturated (mean level 237.6), it could prove nothing.
- The ivy of `sponza` does not show the leak at this pose; the run of 2026-10-04 (graphics topic 38) does.

## References

- `docs/caution-points.md` § *the light passes had a depth margin*; graphics topic 38.
