---
id: 2026-12-28-apple-m6-reversed-depth
title: The reversed depth of the views on macOS, Apple M6 - precision, forward lights on the imposters, look, cost
date: 2026-12-28
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (Debug compiled, not run)
heads:
  projet-alpha: before = main@93640271, after = main@4e871bbd
  emeraude-engine: before = develop@ac66b091, after = develop@fea7345e
  emeraude-base: develop@cde7bc5
idle: load average 0.8 to 3.4 during the cost runs, nothing else known to use the GPU
supersedes: []
tags: [validation, depth, imposters, cost, macos]
---

# The reversed depth of the views on macOS, Apple M6

## Goal

The checks of [the Linux run](2026-12-27-rtx-3070-ti-reversed-depth.md) on a tile-based GPU.

## Setup

1280 x 720, `--window-less`, screen-space lane (the only one there). Cost: 5 launches a side, alternated, warm caches, no frame limit, no vsync, quality factor forced to 1, no layer; each launch is the median of 8 windows of 1.5 s.

## Results

Release and Debug: 0 error, 0 warning.

`depth-precision` (per cent of the pixels which show the panel behind), three launches, three times the same table: 0.0 everywhere, but 0.2 at 1 m for the gaps of 10 m and of 1 mm.

Imposters, forward against resolved, pixels darker by more than 8 levels (`terrain`, `clouds=false`, exposure pinned):

| | With the defect (develop@48f0048a) | After |
|---|---:|---:|
| Sun, first pose, woods (537 600 pixels) | 59 923 | 6 056 |
| Sun, second pose, woods (144 000 pixels) | 38 884 | 458 |

A glTF spot without a shadow, sun off, `imposter-distance=50`, lit pixels which get less than 30 % of the resolved light: 2 608 of 31 033 (develop@ac66b091), then 46 of 32 335. The forward spot is dimmer than the resolved one,
median 0.86 (0.78 before), spread over all the leaves. NOT done: a shadowed spot (no console command makes one).

Look, layer loaded, 0 `VUID-`, 0 `[Error]`: `light-and-shadow-debug`, `terrain`, `water-world`, `sponza`, `city`, `collision-debug`, the click of the editor: nothing wrong, still pictures only.
`reflexion-debug`: the reflection of the ground cut in teeth on the mirror sphere, twice out of twice, not before.

Cost, median of the 5 launches, GPU times in ms:

| | `terrain` before | after | `sponza` before | after |
|---|---:|---:|---:|---:|
| Images per second | 37.6 | 34.3 | 40.2 | 37.0 |
| Frame | 17.687 | 20.102 | 19.774 | 21.838 |
| `ScenePass` | 5.086 | 5.131 | 8.389 | 8.390 |
| `SSAOEffect/trace` | 0.222 | 0.316 | 0.429 | 0.674 |
| `SSGIEffect/internal` | 6.604 | 8.707 | 7.223 | 8.887 |
| `GIDenoiser/atrous` | 1.500 | 1.621 | 1.683 | 1.785 |
| `SSREffect/trace` | 1.275 | 1.418 | not told apart | |
| Shadow map of the sun | 8.904 | 9.141 | not told apart | |

The ranges of the launches do not touch for any difference shown but `ScenePass`. The zones nest and overlap: they are not to be added.

## Observations

- The rasterization does not mind the reversed depth; the effects which READ the depth many times a pixel pay, 23 to 32 % for the SSGI, whose shader did the same work before and after. On the RTX 3070 Ti the same zone did not grow (1.91, then 1.81 ms).
- The cut reflection is corrected ([the run](2026-12-28-rtx-3070-ti-reflections-at-the-edge-of-the-screen.md)), not seen again on macOS yet.
- The forward lamp dimmer than the resolved one is the light of the card instead of the leaf, corrected the same day ([the run](2026-12-28-rtx-3070-ti-lamps-on-the-imposters.md)), not measured on macOS.

## References

- Items `screen-space-effects-slower-with-the-reversed-depth-on-apple`, `imposters-lose-leaves-in-a-forward-light-pass`; [graphics doc 60](../subsystems/graphics/60-the-reversed-depth-of-the-views.md).
