---
id: 2026-12-26-rtx-3500-ada-sparks-of-the-explosions
title: The sparks and the embers of an explosion, pictures and cost, RTX 3500 Ada under Windows
date: 2026-12-26
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX, 80 GB RAM, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: develop@a7e7ca1c
  emeraude-base: develop@bff6350
  projet-alpha.data: main@4972705
idle: true (the cost, processor at 1 to 2 %); the pictures are no measurement
supersedes: []
tags: [explosion, sparks, volumetric, validation, cost]
---

# The sparks and the embers of an explosion, on an RTX 3500 Ada under Windows

## Goal
The same pictures as on Linux, no validation error with this driver and this compiler, and what the sparks cost.

## Setup
- `city`, `revenants=0`, window-less (1280 x 720), a settings copy, ray-traced lane, temporal anti-aliasing on.
- Pictures with the validation layer: a barrel of 4 m on the road held at 130, 330, 570, 1000 and 2000 ms, amounts 0 and 4 at 330 ms, a missile of 9 m
  against a facade (200, 500, 1500), a barrel in the air (330, 800), four more of a barrel in motion.
- Cost without the layer, `Core/Graphics/GPUProfiler/Enabled` on: the barrel held at 15 m, 20 s of load first, then the amounts of sparks and embers at 0, 1, 0, 1, 2.5 s each.

## Results
- Build (MSVC 14.44): Release and Debug, 0 error, 0 warning.
- 16 pictures, 11 checks of 11 (amounts, the refusal of 5, the keys of the preset file, a life of 5151 ms, the removal once over). 0 `VUID-`, the layer proven loaded, exit code 0.
- Beside the pictures of the RTX 3070 Ti: the same, each spark at the same place (looked at, four pairs; the traffic light alone differs, it runs on the clock).
- "What draws the flames and the explosions is ready, 4925 ms after it was asked for." with an empty engine cache and the layer; 7968 ms in the second launch.

`VolumetricMediaEffect`, milliseconds, last / average:

| Age | 0 | 1 | 0 | 1 |
|---|---|---|---|---|
| 130 ms | 0.833 / 0.857 | 0.830 / 0.872 | 0.898 / 0.881 | 0.833 / 0.864 |
| 330 ms | 1.115 / 1.124 | 1.230 / 1.141 | 1.105 / 1.136 | 1.193 / 1.137 |
| 1000 ms | 1.755 / 1.640 | 1.650 / 1.638 | 1.692 / 1.647 | 1.645 / 1.647 |
| 3500 ms (embers alone) | 0.029 / 0.029 | 0.030 / 0.029 | 0.029 / 0.029 | 0.030 / 0.029 |

## Observations
- On the averages, no cost to be seen: the amounts 0 and 1 differ by less than two readings of the same amount. The last values at 330 ms are 0.1 ms higher with
  the sparks, both times: one frame each.
- The shaders took 5 to 8 s to be ready in the background, longer in the second launch although the engine's cache was no longer empty. Until then an explosion
  is not drawn, no frame waits (graphics doc 50). The cause was not looked for.

## References
- `docs/subsystems/graphics/51-the-sparks-of-an-explosion.md`; the other machines: `2026-12-26-rtx-3070-ti-sparks-of-the-explosions`, `2026-12-26-apple-m6-sparks-of-the-explosions`.
