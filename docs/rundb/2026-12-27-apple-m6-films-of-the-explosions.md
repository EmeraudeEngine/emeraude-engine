---
id: 2026-12-27-apple-m6-films-of-the-explosions
title: The films of the explosions on macOS, picture, choice and cost
date: 2026-12-27
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@f0269354
  emeraude-engine: develop@847ba406
  emeraude-base: develop@be18a82
idle: true (load average 0.9 to 1.4)
supersedes: []
tags: [explosion, volumetric, film, impostor, cost, macos]
---

# The films of the explosions on macOS

## Goal
Does the light version of the explosions look like the volume on MoltenVK, does the choice between the two hold, and what does it save there?

## Setup
- `city`, screen-space lane, 1280 × 720, window-less. `Core/Graphics/PostProcessing/Combustion/VolumeCount` 0 (films alone), 32 (volumes alone), 4 (the default).
- Picture: camera (24, 5, 4), explosion (24, 0.6, −24), about 9 degrees above. One seed.
- Cost: no layer, no vertical synchronization, no limit, 12 s before the first reading, ten explosions held at 250 ms. 32 and 4: three launches each, alternated, five readings each; 0: one launch.

## Results
- Release and Debug build, 324/324, 0 error, 0 warning (Debug not run). 0 `VUID-`, 0 `[Error]`, exit 0 on 12 launches, the layer loaded in the 5 which are not measurements.
- `VolumeCount` 0: the three films whole 6.2 s after the scene was ready. 32: no film.
- Mean linear colour of the fire and the smoke (x 450–860, y 240–500), film / volume: 250 ms 0.105 0.061 0.036 / 0.105 0.064 0.039; 700 ms 0.041 0.033 0.030 / 0.049 0.038 0.033; 1500 ms 0.038 0.035 0.034 / 0.040 0.036 0.036.
- **The ring of dust is wrong**: the volume lays a wide ring toward the camera, sunlit; the film a thin flat band at the foot of the smoke, its near half and its sunlit part missing at the three moments.
- Choice: nothing vanished; against the first picture, 0.64 / 255 after going away and back, 0.55 after the slot was switched off and on. A colour changed live gives a fourth film. Scene unloaded with an explosion held, loaded again: three films again.
- A stall of 4 s (`light-and-shadow-debug`): 0.15 s after the resume the explosion is 458, 459, 460 ms old (458, 461, 486 in a second launch) of 2821 ms, drawn in the six pictures. First start with empty caches: seen from its first instant.

| Median of averages, ms | 32 | 4 | 0 |
|---|---|---|---|
| Frame, no explosion | 17.62 | 17.00 | 16.91 |
| Frame, ten explosions | 29.02 | 26.89 | 21.73 |
| `VolumetricMediaEffect` | 8.11 | 7.16 | 2.63 |
| … `full` | 8.11 | 6.87 | 2.34 |
| … `reflected` | 1.01 | 0.89 | 0.23 |
| … `smoke` | 0.65 | 0.30 | 0.01 |
| … `smokeShadow` | 0.10 | 0.10 | 0.08 |

## Observations
- The empty frame moved from 16.9 to 17.8 ms between launches: a difference under 1 ms on `Frame` says nothing.
- With the default of 4, ten explosions gain about 1 ms of the 5.5 which the films alone gain. A default of 2 was not measured.
- Ten explosions from the first position: the sunlit column has a hard vertical left edge, about 200 pixels high (the plane of a building's shadow?). Not separated.
- `hold()` answers the light of before the hold.

## References
Graphics doc 55, item `fire-and-explosion-volumes`, runs `2026-12-27-rtx-3070-ti-films-of-the-explosions` and `2026-12-27-rtx-3500-ada-films-of-the-explosions`.
