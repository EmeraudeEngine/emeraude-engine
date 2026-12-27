---
id: 2026-12-27-rtx-3070-ti-films-of-the-explosions
title: The films of the explosions against their volumes, picture and cost
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, kernel 7.2.9"
    driver: "NVIDIA (620.70.10), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@5084aa5f + the working tree of this lot
  emeraude-engine: develop@9466e72e + the working tree of this lot; "before" is develop@9466e72e
  emeraude-base: develop@c92670f
idle: true for the times (the desktop and a terminal, the GPU 4 to 11 % busy before each series); the pictures were taken one instance at a time
supersedes: []
tags: [explosion, volumetric, film, impostor, cost, ab]
---

# The films of the explosions

## Goal
The explosions which are small on screen or past a budget are drawn by a film the engine takes of its own volume. Does it look like the volume, and what does it save?

## Setup
- `--window-less` (1280 × 720), `--disable-cef`, `city`, `revenants=0`, a settings copy. `Core/Graphics/PostProcessing/Combustion/VolumeCount`: 0 = films alone, 32 = volumes alone, 4 = the default.
- Pictures: screen-space lane, exposure pinned, the sun's clock stopped, a barrel of 4 m at 22 m held at an age, sparks and embers off; the film (two launches of the same film) against four seeds of the volume. The mean over the
  pixels which change, in linear light, from the 8-bit screenshots.
- Times: ray-traced lane, vertical synchronization off, no frame limit, the GPU profiler on; the GPU loaded for 9 s first. Each figure is the median of 16 readings over 1.6 to 1.8 s (at 8 explosions, `VolumeCount` 4, the first one is the mean of two readings of the moving average); two to four launches of a side.

## Results

### The picture
| By day | Film | Volume |
|---|---|---|
| 250 ms | 0.098 / 0.042 / 0.022 | 0.093 / 0.041 / 0.022 |
| 700 ms | 0.071 / 0.038 / 0.023 | 0.070 / 0.040 / 0.026 |
| 1500 ms | 0.048 / 0.039 / 0.041 | 0.054 / 0.041 / 0.039 |

The light the fire adds at 100 ms, film over volume: 1.05 / 1.05 / 1.09. Before the fire was gathered as the grid of light gathers it: 1.22 / 1.15 / 1.21.

`VolumeCount` 32 against the version of before, two launches of each: 0.021 to 0.039 levels of 255 between the two versions, 0.017 to 0.025 between two launches of one version.

Validation layer loaded, both lanes: on the ground, against a wall, in the air, by night, from 20, 40 and 60 degrees above, ten at once, a camera which comes near then goes back, a colour changed live, the slot switched
off and on: 0 `VUID-`, 0 `[Error]`, exit 0.

### The cost
Barrels of 3 m along a street, held at 250 ms, `VolumetricMediaEffect/full` then `Frame`, milliseconds:

| Explosions | before | `VolumeCount` 4 | 0 | 32 |
|---|---|---|---|---|
| 0 | 0.04, 7.1 | 0.04, 7.1 | 0.04, 7.2 | 0.04, 7.2 |
| 1 | 1.67 / 1.66, 9.3 | 1.13 / 1.11, 8.8 | 0.10, 7.4 | 1.14, 8.8 |
| 4 | 5.46 / 4.52, 13.8 | 3.93 / 2.97, 12.5 | 0.24, 8.1 | 3.91, 12.8 |
| 8 | 6.81 / 6.60, 17.1 | 4.42 / 3.27, 13.8 | 0.51, 10.2 | 4.77, 15.2 |
| 16 | 7.38 / 7.50, 18.7 | 5.03 / 4.24, 15.4 | 1.46, 11.1 | 6.12, 17.3 |
| 24 | 9.22 / 8.43, 21.2 | 6.24 / 4.78, 16.7 | 2.16, 11.7 | 6.95, 18.6 |

Barrels of 4 m side by side, two rows of four at 18 and 23 m, `reduced` + `full` + `reflected`, then `Frame`:

| Explosions, age | before | `VolumeCount` 4 |
|---|---|---|
| 1 at 300 ms | 1.5, 8.6 | 1.5, 8.6 |
| 4 at 300 ms | 3.9 to 4.5, 11.8 to 12.8 | 4.1 to 4.8, 11.9 to 12.6 |
| 8 at 300 ms | 6.7, 16.4 | 4.4, 14.4 |
| 4 at 1100 ms | 5.7 to 6.0, 13.2 to 15.8 | 5.8 to 6.4, 13.0 to 15.6 |
| 8 at 1100 ms | 9.7, 17.4 | 6.5, 14.1 |

- Filming: 0.23 to 0.28 ms a frame, for the 48 frames of each film (`VolumetricMediaEffect/films`), 0 afterwards.
- GPU memory in use with every explosion alive: 2309 to 2333 MiB before, 2323 to 2401 now.

## Observations
- Some readings are not kept in the tables: in twelve series out of ninety-six a march took 2 to 7 times its time for one or two seconds, before as now (worst reading 48.6 ms before, 21.5 now), the other zones unchanged. It is the
  known item `long-gpu-passes-stretch-once-after-launch`.
- One volume alone along the street costs a third less than before, for the same picture and with `VolumeCount` 32 too. Close up, in the reduced pass, it costs the same. The cause was not looked for.
- Read at one point, the shadow of a building cut a card with a hard black line; it is now read at eight points through the smoke.
- An explosion filmed because the camera had its back to it stayed a film once the camera came back: corrected in this lot.
- The analysers' corrections came after the times and the pictures: the shaders say the same, the explosions were launched again with the layer loaded and under ASan and UBSan, 0 error.

## References
`docs/subsystems/graphics/55-the-films-of-the-explosions.md`, item `fire-and-explosion-volumes` (lot 7), runs `2026-12-27-rtx-3070-ti-explosions-at-rest`, `2026-12-27-rtx-3070-ti-fire-in-the-reflections`.
