---
id: 2026-12-25-rtx-3500-ada-imposter-lit-after-the-filter-validation
title: The imposters lit one texel at a time on Windows, RTX 3500 Ada - validation, water, forest before and after, and what the rendering thread does with the far shadows
date: 2026-12-25
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 621.47, Vulkan 1.4.357; 'Intel(R) RaptorLake-S Mobile Graphics Controller', driver 101.7095, Vulkan 1.4.323"
build: Release (Debug built, not launched)
heads:
  projet-alpha: main@46adbd9f
  emeraude-engine: develop@0c012167 (before - develop@5ef4099a; the "after" side of the still-camera series - develop@4cea5a80)
  emeraude-base: develop@aa9b811
idle: true before each launch (CPU 0 to 14 %, GPU 0 to 1 %), except one launch of the thread profile (CPU 60 % on one instantaneous reading, its numbers agree with its pair)
supersedes: []
tags: [validation, vegetation, lod, imposter, shadows, sea, cpu, render-thread]
---

# The imposters lit one texel at a time on Windows, RTX 3500 Ada

## Goal

Does the lot build, validate and look right on Windows, what does it cost, does the water move; and why do the far shadows of a forest slow the frame there while the GPU is a third idle.

## Setup

`--window-less` 1280×720. `terrain`, `day-duration=100000,start-phase=25`, ray-traced lane, no validation layer, exposure pinned, perceptual quality factor held at 1, launches alternated old1 new1 old2 new2.
The water: `forest=false,clouds=false` on top, the camera still 12 m above the sea at (4500, 6000), mean absolute change of the lower half between two captures about two seconds apart, of 255.

The rendering thread: engine 0c012167, two launches with the far shadows (the default) and two with `distant-tree-shadows=false`, two readings of 5 s per pose. CPU time by `GetThreadTimes` (user and kernel), divided
by the images. The thread is the only one whose stack (`StackWalk64`) holds `Core::renderingTask`. About 1900 stacks per pose give the inclusive shares.

## Results

- Builds Release and Debug: 0 error, 0 warning. cppcheck 0, clang-tidy 21.1.6 0 finding in the engine.
- Validation layer loaded, 0 `VUID-`, 0 `[Error]`, exit 0: `terrain` in both lanes, `city`, `citadel`, `liminal` ray-traced.
- Intel UHD, `terrain`, screen-space, layer loaded, 460 m: 0 `VUID-`, exit 0, the picture right by eye, 4.8 images per second.
- The water: old 0.069, 0.069, 0.069; new 6.662, 5.493, 6.131.

The forest, old1 old2 → new1 new2:

| Pose | Images/s | Sun shadow maps, ms | ScenePass, ms | GPU load, % |
|---|---|---|---|---|
| 460 m | 52.4 50.4 → 51.9 49.7 | 4.60 4.62 → 3.58 3.56 | 6.43 6.35 → 6.77 6.78 | 75 74 → 71 70 |
| 330 m | 51.7 50.7 → 49.7 49.9 | 5.33 5.34 → 4.29 4.26 | 8.20 8.95 → 8.59 9.28 | 95 96 → 93 91 |
| 760 m | 50.7 49.9 → 49.9 50.2 | 2.34 2.34 → 1.93 1.92 | 6.34 6.28 → 6.61 6.71 | 58 58 → 57 58 |

Grain: pixels standing more than 60/255 above their neighbours, of 589 000: about 60 → 340 at 460 m, 0 or 1 → about 14 at 760 m, unchanged at 330 m. Camera still, 8 consecutive frames, mean change
between two of them: 0.61 → 0.97 at 460 m, 0.49 → 0.69 at 760 m; share of pixels above 20/255: 0.00 % on both.

The CPU time of the rendering thread per image, ms (images/s):

| Pose | With the far shadows | `distant-tree-shadows=false` |
|---|---|---|
| 460 m | 19.88 19.77 19.27 19.56 (49 to 52) | 16.70 17.04 17.06 17.17 (57 to 59) |
| 760 m | 20.09 20.31 19.77 19.89 (48 to 50) | 17.31 17.03 17.40 17.50 (57 to 59) |

The thread uses 97 to 100 % of a core in the 16 readings, almost all in user mode. So does the logic thread, on its own core.

Inclusive shares of the rendering thread, % (two launches each; they overlap and do not add up):

| Function | 460 m with | 460 m without | 760 m with | 760 m without |
|---|---|---|---|---|
| `Scene::populateRenderLists` | 27.7 28.2 | 33.2 32.7 | 27.2 28.1 | 32.2 32.8 |
| `Scene::renderOpaque` | 33.2 33.6 | 38.6 38.3 | 36.3 34.7 | 39.3 39.8 |
| `Scene::castShadows` | 29.7 28.2 | 17.8 17.5 | 27.4 27.5 | 17.2 16.6 |
| → `Scene::populateShadowCastingRenderList` | 18.5 16.7 | 16.6 16.2 | 18.8 18.3 | 16.7 15.9 |
| → `RenderableInstance::Abstract::castShadows` | 9.8 10.0 | 1.2 1.1 | 7.6 8.3 | 0.6 0.7 |

## Observations

- **The rendering thread sets the pace, with or without the far shadows**: it fills its core, the GPU waits for it. That is why a shadow map 1 ms cheaper on the GPU brings no image per second here.
- The far shadows add 2.4 to 3.2 ms to it, nearly all in `Scene::castShadows()`: the draws of the far casters, and a longer selection.
- Building the lists of the frame, for the views and for the shadows, is close to half of the thread: what the profile of 2026-12-16 found on 10000 balls.
- The far crowns have light and dark leaves; no black or missing crown; the change of hue at the switch is much weaker at 330 m. The price is a finer grain.
- No program database: the names come from the exports of the library, a function that is not exported takes the name of its neighbour. Only the names that fit the chain of calls are quoted.
- Not run: a moving camera, a Debug launch, the base suite on these heads, `city`, `citadel` and `liminal` in screen-space.

## References

- `2026-12-25-rtx-3500-ada-imposter-shadows-validation` (the question this run answers), `2026-12-25-rtx-3070-ti-imposter-lit-after-the-filter`, `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`.
- Items `render-lists-rebuilt-every-frame-cpu-cost`, `far-shadows-frame-pace-on-windows`; graphics topic 24-15e.
