---
id: 2026-12-27-rtx-3070-ti-live-dust-of-the-films
title: The dust of the filmed explosions marched live, picture and cost
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, kernel 7.2.9"
    driver: "NVIDIA (620.70.10), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@f0269354 + the lit smoke of particles, for the new version; main@f0269354 for "before"
  emeraude-engine: develop@159a7815 + this lot and the lit smoke of particles; "before" is develop@159a7815. The light of the ring was compared earlier the same day on develop@847ba406 + the same two lots
  emeraude-base: develop@be18a82
idle: true for the times (load average 1.5, no other instance, no build); the pictures were taken one instance at a time
supersedes: []
tags: [explosion, volumetric, film, dust, cost, ab]
---

# The dust of the filmed explosions, marched live

## Goal
The ring of dust of a filmed explosion was a flat card: a line seen from above (found on the Apple M6 and the RTX 3500 Ada the same day). It is now marched for every filmed explosion, in the pass of reduced size. Does it look like
the ring of the volume, and what does it cost?

## Setup
- `--window-less` (1280 × 720), `--disable-cef`, `city`, `revenants=0`, a settings copy with the temporal anti-aliasing off. `Core/Graphics/PostProcessing/Combustion/VolumeCount`: 0 = films alone, 4 = the default, 32 = volumes alone.
- Times: screen-space lane, vertical synchronization off, no frame limit, the GPU profiler on, the GPU loaded for 8 to 9 s first; barrels of 4 m side by side, held at 300 and 1100 ms. Each figure is the median of 16 readings, one launch of a side.
- Pictures: the validation layer loaded, except the comparison of the light of the ring.

## Results

### The light of the ring, film over volume
Mean of the pixels of the ring, by day, one explosion of 4 m, 250 then 700 ms:

| Seen from | read at points (kept) | the noise integrated along each step (dropped) |
|---|---|---|
| 5 m up, 24 m away | 0.95 / 0.93 | 0.82 / 0.85 |
| 13 m up, 16 m away | 0.90 / 0.89 | 0.58 / 0.70 |
| 22 m up, 8 m away | 0.95 / 0.97 | 0.84 / 0.99 |

### The cost, milliseconds, `media/full` + `media/reduced` + `media/reflected`
Films alone (`VolumeCount` 0):

| Explosions, age | before | sum | marched | sum | `Frame`, before → marched |
|---|---|---|---|---|---|
| 0 | 0.035 + 0.068 + 0.035 | 0.14 | 0.041 + 0.011 + 0.035 | 0.09 | 4.51 → 4.51 |
| 1, 300 ms | 0.091 + 0.068 + 0.093 | 0.25 | 0.133 + 0.118 + 0.139 | 0.39 | 4.75 → 4.92 |
| 1, 1100 ms | 0.090 + 0.068 + 0.087 | 0.25 | 0.130 + 0.140 + 0.153 | 0.42 | 4.64 → 4.93 |
| 4, 300 ms | 0.267 + 0.068 + 0.120 | 0.46 | 0.246 + 0.379 + 0.364 | 0.99 | 5.51 → 6.18 |
| 4, 1100 ms | 0.266 + 0.068 + 0.122 | 0.46 | 0.254 + 0.525 + 0.430 | 1.21 | 4.94 → 5.79 |
| 8, 300 ms | 1.068 + 0.068 + 0.183 | 1.32 | 0.575 + 0.565 + 0.590 | 1.73 | 7.92 → 8.47 |
| 8, 1100 ms | 0.670 + 0.068 + 0.193 | 0.93 | 0.492 + 0.721 + 0.731 | 1.94 | 5.53 → 6.65 |

The default (`VolumeCount` 4):

| Explosions, age | before | sum | marched | sum | `Frame`, before → marched |
|---|---|---|---|---|---|
| 1, 300 ms | 0.183 + 0.867 + 0.386 | 1.44 | 0.216 + 0.684 + 0.358 | 1.26 | 6.05 → 5.87 |
| 1, 1100 ms | 0.201 + 0.962 + 0.375 | 1.54 | 0.237 + 0.845 + 0.398 | 1.48 | 6.02 → 6.05 |
| 4, 300 ms | 0.498 + 2.371 + 0.942 | 3.81 | 0.568 + 2.452 + 1.033 | 4.05 | 8.97 → 9.28 |
| 4, 1100 ms | 0.684 + 3.589 + 1.180 | 5.45 | 0.770 + 3.706 + 1.462 | 5.94 | 10.02 → 10.55 |
| 8, 300 ms | 0.823 + 18.898 + 2.432 (a spike) | none | 0.675 + 4.813 + 1.212 | 6.70 | 28.80 (a spike) → 13.44 |
| 8, 1100 ms | 1.374 + 3.405 + 1.273 | 6.05 | 0.502 + 3.966 + 1.524 | 5.99 | 10.75 → 10.81 |

### The pictures
- Against a wall, in the air, by night, from 20, 40 and 60 degrees above, ten at once, a fade, a colour changed live, the slot off and on, in the fog (on develop@847ba406 + the lots); a mirror on the ground, the windows and a car of
  `city` with the resolved sun, a wall with 32 volumes (on develop@159a7815 + the lots): 0 `VUID-`, 0 `[Error]`, exit 0. The mirror and the windows in both lanes.
- The reflection takes half the steps: 1 level of 255 darker, 1.56 at most on average over the pixels.

- With the temporal anti-aliasing on (`city` at dusk, against a wall, then an explosion left to live): no trail, no stray pixel, 0 `VUID-`.
- The film against the volume there, one explosion of 4 m at 16 m, two seeds, held at the same age. Pixels changed by more than 0.01, and their mean in linear light (the anti-aliasing on):

| Age | Film, seeds 5 and 2 | Volume, seeds 5 and 2 |
|---|---|---|
| 300 ms | 759 000, 750 000; 0.522 / 0.305 / 0.134 | 746 000, 762 000; 0.515 / 0.291 / 0.105 |
| 900 ms | 128 000, 135 000; 0.104 / 0.069 / 0.072 | 172 000, 174 000; 0.100 / 0.067 / 0.072 |
| 1400 ms | 91 000, 116 000; 0.158 / 0.109 / 0.120 | 125 000, 129 000; 0.144 / 0.096 / 0.124 |

(the means are those of seed 5)

## Observations
- The smoke of a film covers a quarter less of the picture than that of the volume at 900 ms, for the same light. Not looked for: the film was not changed there.
- ⚠️ The spike of 18.9 ms on `media/reduced` is on the version of BEFORE: item `long-gpu-passes-stretch-once-after-launch`. That row compares nothing.
- The first form of the shader kept the code of the films in the full pass: every pixel paid for it, films or not. Moved to the reduced pass, the full one is cheaper than before from 4 explosions on.
- An `out` parameter left unwritten on an early return drew green and magenta pixels along the edges, with no message of the validation layer: found by counting the pixels of colours the scene cannot hold, corrected before these times.

## References
- Graphics doc 55 § The dust, marched, § Cost; `docs/caution-points.md`, *Shader code a pixel never runs slows it down*.
- Runs `2026-12-27-rtx-3070-ti-films-of-the-explosions`, `2026-12-27-apple-m6-films-of-the-explosions`, `2026-12-27-rtx-3500-ada-films-of-the-explosions`.
- Not run: macOS, Windows, AMD.
