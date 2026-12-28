---
id: 2026-12-28-rtx-3070-ti-smoke-out-of-the-mirror-without-fog
title: The mirror under a smoke of sprites with the fog switched off, RTX 3070 Ti
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@4e871bbd
  emeraude-engine: develop@4d3fce6b ("before"), develop@b8f4e78f with the change of `FrameContext::spritesInPicture`, uncommitted at the time of the run ("after")
  emeraude-base: develop@cde7bc5
idle: false (the machine compiled; pictures alone, no timing)
supersedes: []
tags: [reflections, particles, smoke, screen-space, fog]
---

# The mirror under a smoke of sprites with the fog switched off

## Goal
With the fog switched off the hole left by a smoke in the mirror had a hard border (the runs of the same day on the Apple M6 and the RTX 3500 Ada). Is it as soft as with the fog once the reflections read the light of the sprites there too?

## Setup
`light-and-shadow-debug` with `particles=smoke,mirror-ground=true`, `--window-less` (1280 × 720), screen-space lane, start pose; with the fog, then after `PostProcess.disable(Fog)`. Two pictures of each case before, three after. After: the validation layer proven loaded, the
synchronization validation with the fog off.

## Results
Red of the reflected bricks across the border of the hole, one column out of four from x = 760, lines 525 to 535, 0 to 255:

| | |
|---|---|
| Fog off, before | 4, 4, 4, 4, 6, 7, 8, **82**, 96, 101, 99, 96, 93 |
| Fog off, after | 5, 6, 10, 18, 36, 55, 83, 98, 102, 102, 99, 96, 93 |
| Fog on, after | 8, 9, 13, 22, 40, 53, 80, 93, 98, 98, 95, 92, 89 |

The reflected trunk is whole again (red, one column out of three from x = 644, lines 532 to 566): 99, 25, 11, 9 before, 155, 155, 139, 111 after, 151, 151, 134, 107 with the fog. With the fog on, the picture is the one of before to the eye. 0 `VUID-`, 0 `SYNC-HAZARD`, 0 `[Error]`, exit 0.

## Observations
- ⚠️ The run `2026-12-27-rtx-3070-ti-smoke-out-of-the-mirror` says "The same without the fog": that is wrong, its hole had this hard border.
- The cost was not measured: the graphics card was in use. The path is the one of the fog, measured at 0.02 ms with a smoke in that run.
- A stack with neither fog nor haze keeps the hard border, on purpose (graphics doc 13-12 § 11).

## References
Graphics docs 13-12 § 11 and 58; runs `2026-12-28-apple-m6-smoke-out-of-the-mirror` and `2026-12-28-rtx-3500-ada-smoke-out-of-the-mirror`.
