---
id: 2026-12-27-apple-m6-shadow-of-the-smoke
title: The shadow of the smoke on macOS, its picture, its cost and the first launch of its shaders, Apple M6
date: 2026-12-27
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), Vulkan 1.3.357"
build: Release
heads:
  projet-alpha: main@3c9886d2
  projet-alpha.data: main@4972705
  emeraude-engine: develop@81ea1ddd
  emeraude-base: develop@1026c92
idle: true (load 1.2, a terminal at 10 to 16 % of a core; the GPU read 44 % busy just before the launch with the shadow and 0 % before the one without: the frames with one barrel agree within 0.2 ms)
supersedes: []
tags: [validation, explosion, smoke, volumetric, shadow, cost, pipeline]
---

# The shadow of the smoke, on Apple M6

## Goal
Does the shadow which the smoke casts compile and draw on Metal, in the screen-space lane? Is it the same as on Linux, what does it cost, and does the scene take longer to load?

## Setup
`city`, `revenants=0`, `--window-less`. The same script on two launches, `Core/Graphics/PostProcessing/Combustion/ShadowsEnabled` at true then false: seven pictures with the validation
layer, then the times without it, the GPU profiler on. Then `beams`, `sponza` and `default` with the layer.

## Results
- Build: 409 steps, 0 error, 0 warning.
- Pictures: "DONE 7 pictures; 0 wrong" on both sides; 0 `VUID-` with the layer inserted, 0 `[Error]`, exit 0. The shadow falls at the same places as on Linux; enlarged, with the difference
  multiplied by four: smooth edges, no square, no band, no shadow on a wall which the smoke does not hide.
- The materials: 13 pictures taken without the shadow against those of engine bc25d498: mean absolute difference 0.23 to 0.64 out of 255, at most 0.41 % of the pixels over 20.
- `beams`, `sponza`, `default`: 0 `VUID-`, 0 `[Error]`, no shader refused.
- Times in milliseconds, without -> with, mean of two readings, one launch of each side (`DeferredLights` is a zone inside `ScenePass`):

| Explosions, age | Frame | `ScenePass` | of which `DeferredLights` | `VolumetricMediaEffect` |
|---|---|---|---|---|
| 1 at 300 ms | 20.04 -> 19.91 | 8.36 -> 8.17 | 0.36 -> 0.55 | 2.71 -> 2.73 |
| 4 at 300 ms | 26.69 -> 28.32 | 8.55 -> 10.13 | 0.45 -> 2.18 | 8.87 -> 8.85 |
| 8 at 300 ms | 33.60 -> 40.40 | 8.78 -> 15.32 | 0.58 -> 6.70 | 14.85 -> 14.91 |
| 1 at 1100 ms | 20.32 -> 20.18 | 8.36 -> 8.16 | 0.36 -> 0.50 | 3.10 -> 3.12 |
| 4 at 1100 ms | 34.79 -> 34.93 | 8.56 -> 8.70 | 0.45 -> 0.76 | 17.23 -> 17.19 |
| 8 at 1100 ms | 45.51 -> 46.30 | 8.80 -> 9.55 | 0.58 -> 1.11 | 27.43 -> 27.44 |

- Loading of `city`, caches warm: 2.9 s, as at bc25d498.
- First launch of these shaders, caches cold: 334 slow pipelines, 50.4 s in total, most of it one after the other on a single thread. "What draws the flames and the explosions is ready,
  47981 ms after it was asked for". The next launches: 0 slow pipeline, 465 to 533 ms.

## Observations
- As on the RTX 3070 Ti, the surfaces which READ the shadow pay, not the pass which writes it, and one case is dear: eight explosions in full fire, 6.8 ms on a frame of 33.6.
- The zone of the writing pass answers 0.01 to 0.02 ms and does not grow with the number of explosions: not to be trusted on MoltenVK.
- ⚠️ At the first launch no volumetric explosion can be drawn for 48 s. A cold launch of engine e357ab16, without the layer, had 336 slow pipelines, 36.7 s and 34.5 s: the two
  conditions differ, so the share of the new shaders is not known.
- With and without the shadow, the walls in the shade are lighter and bluer by day than on Linux and some are black by night: probably the lane (no ray tracing here), not proven.
- Not run: Debug, a window.

## References
- Graphics doc 52 § The shadow of the smoke; runs `2026-12-27-rtx-3070-ti-shadow-of-the-smoke`, `2026-12-27-rtx-3070-ti-explosions-at-rest`.
