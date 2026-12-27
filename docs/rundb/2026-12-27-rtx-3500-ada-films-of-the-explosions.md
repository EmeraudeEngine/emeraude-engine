---
id: 2026-12-27-rtx-3500-ada-films-of-the-explosions
title: The films of the explosions on Windows, picture, choice and cost
date: 2026-12-27
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@f0269354
  emeraude-engine: develop@847ba406
  emeraude-base: develop@be18a82
idle: true (on mains; CPU 2 to 22 %, GPU 1 to 5 % before each launch; 84 to 86 °C during)
supersedes: []
tags: [explosion, volumetric, film, impostor, cost, windows]
---

# The films of the explosions on Windows

## Goal
Does the light version of the explosions look like the volume on Windows, does the choice between the two hold, and what does it save there?

## Setup
- `city`, the default lighting lane (the report does not name it; it compares its pictures with the screen-space one), 1280 × 720, window-less. `Core/Graphics/PostProcessing/Combustion/VolumeCount` 0 (films alone), 32 (volumes alone), 4, and absent.
- Picture: camera (24, 5, 4), explosion (24, 0.6, −24), about 9 degrees above. One seed, one launch each.
- Cost: no layer, no vertical synchronization, no limit, ten barrels held at 250 ms, 12 readings after 12 s, two launches each, alternated (0: one launch).

## Results
- Release and Debug build, 0 error, 0 warning (Debug not run). 0 `VUID-`, 0 `[Error]`, exit 0 on the five launches with the layer.
- **The ring of dust is wrong**. Mean brightening of the road in front of the explosion (x 500–760, y 425–480), levels of 255:

| Age | Film | Volume |
|---|---|---|
| 250 ms | 8.6 | 19.0 |
| 700 ms | 2.2 | 12.8 |
| 1500 ms | 0.3 | 4.0 |

- Colour, light and smoke agree, the film a little softer. No black line, no edge of a card, no hole.
- Choice: `VolumeCount` absent answers 2 on that build (`EMERAUDE_RENDERING_HIGH_QUALITY_DEFAULTS` Off). Nothing vanished. Against the first picture, mean levels / share of the pixels over 16: 0.57 / 0.37 % after going away and back, 0.43 / 0.28 % after the slot was switched off and on.
- A colour changed live gives a fourth film. Scene unloaded while a barrel burns, loaded again, a new explosion: exit 0.
- A stall of 4 s: the state about 158 ms after the resume. Suspended 50 ms after the explosion: 462, 465, 466, 478 ms old. Suspended at once: 411, 413, 411, then 76, 130, 72, 71, 78. Without a stall: 129, 128, 128, 146. Alive every time.

| Median, ms | 32 | 4 | 0 |
|---|---|---|---|
| `VolumetricMediaEffect` | 4.42, 4.89 | 3.34, 3.28 | 0.63 |
| … `reflected` | 1.16, 1.20 | 0.88, 0.85 | 0.20 |
| … `smoke` | 0.25, 0.24 | 0.10, 0.10 | 0.00 |
| … `smokeShadow` | 0.03 | 0.03 | 0.03 |
| Frame | 13.29, 13.53 | 11.73, 11.82 | 8.48 |

## Observations
- The defect is seen from 9 degrees above only: graphics doc 55 said "over 40 degrees or so".
- Not run: Debug, a window, the Intel GPU, a default of 2 in the cost, an explosion against a wall or in the air.

## References
Graphics doc 55, item `fire-and-explosion-volumes`, runs `2026-12-27-rtx-3070-ti-films-of-the-explosions` and `2026-12-27-apple-m6-films-of-the-explosions`.
