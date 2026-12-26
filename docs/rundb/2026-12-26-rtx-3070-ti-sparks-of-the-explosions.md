---
id: 2026-12-26-rtx-3070-ti-sparks-of-the-explosions
title: The sparks and the embers of an explosion, held, filmed and under the sanitizers, RTX 3070 Ti
date: 2026-12-26
kind: validation
machines:
  - hardware: "Desktop, Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (+ Intel UHD 770)"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA GeForce RTX 3070 Ti', driver 'NVIDIA' (620.70.10), Vulkan 1.4.357"
build: Release (and a clang ASan + UBSan tree for the last series)
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: develop@ea15491f with the working tree of the sparks
  emeraude-base: develop@bff6350
idle: false (the desktop's applications open, some runs beside a static analysis: nothing here is a measurement of cost)
supersedes: []
tags: [explosion, sparks, volumetric, validation]
---

# The sparks and the embers of an explosion

## Goal
Do the sparks look right by night and by day, against a ground, a slope, a wall and in the air, in front of the smoke and behind it, without a validation
error nor a memory error?

## Setup
- `--window-less` (1280 x 720), `--disable-cef --disable-audio`, a settings copy (temporal anti-aliasing on, 60 images/s at most), `Auto` lighting lane,
  `--set-vk-layers=VK_LAYER_KHRONOS_validation`, the layer proven loaded.
- Pictures: `BlastVolume.detonate(Q, x, y, z, <preset>, <radius>, 0, 7)`, `BlastVolume.hold(Q, Q, <ms>)`, `Core.RendererService.screenshot()`.
- Films: `Core.RendererService.temporalCapture(270, 6, "Core.SceneManagerService.BlastVolume.detonate(...)")`, without the layer.

## Results
| Scene | What | Ages held, ms | `VUID-` |
|---|---|---|---|
| `basic-scenery` | barrel, 4 m, on a beach by night | 60, 130, 230, 330, 570, 1000, 2000, 3300 | 0 |
| `terrain` | the same on a wooded slope by day | the same | 0 |
| `city` | barrel, 4 m, on a road by night | 130, 230, 330, 570, 1000, 2000 | 0 |
| `city` | missile, 9 m, against a facade | 200, 350, 500, 900, 1500, 3000 | 0 |
| `city` | barrel, 4 m, 12 m above the road | 150, 330, 800, 1600 | 0 |
| `city` | amounts 0, 1 and 4, at 330 ms | 330 | 0 |

- `durationMS` of the barrel: 5151 with embers, 2600 without any spark nor ember.
- Refused: `sparks` at 5 ("Out of range: … sparks and embers [0, 4]."), `embers` at `nan` ("Argument 'embers' expects a float, got 'nan'.").
- Films of 270 images, a barrel on the road and a missile on the facade: the longest image 19.8 and 17.4 ms, at 60 images/s.
- The three files of the `BlastPresets` store with the keys `Sparks` and `Embers`: read, the values shown by `getState`.
- "What draws the flames and the explosions is ready, 297 ms after it was asked for." (411 ms in `terrain`), driver's cache not empty.
- ASan + UBSan (clang): 60 explosions against walls (15), ground (27) and nothing (18), a shot of the player, a change of scene while one burns: 0 report.

## Observations
- The first pictures of `city` were wrong: with an exposure made for the night a spark reached tens of thousands in the exposed unit, and its halo hid
  its streak and the fire. Held back at 1000, all alike.
- A missile threw sparks as thick as logs while their thickness followed its size: it follows the square root now.
- An engine older than this change refuses a preset file which holds the two new keys (an unknown key refuses the file): the data and the engine go together.

## References
- `docs/subsystems/graphics/51-the-sparks-of-an-explosion.md`, item `fire-and-explosion-volumes`.
