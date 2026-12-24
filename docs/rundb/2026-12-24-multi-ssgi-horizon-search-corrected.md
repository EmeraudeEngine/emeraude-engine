---
id: 2026-12-24-multi-ssgi-horizon-search-corrected
title: SSGI's horizon search as delivered - V = 1 on an open plane from every view, and what it costs on two GPUs
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB and Intel UHD Graphics 770"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "NVIDIA 620.70.10, Vulkan 1.4.357; Mesa 25.0.7 (ANV); llvmpipe, Mesa 25.0.7 (the planes)"
build: Release
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@953c96a2 + the correction of SSGI.cpp, not committed when it was measured
  emeraude-base: develop@f6567fb
idle: false (no build and no other instance during a pass; the CPU not idle)
supersedes: [2026-12-24-rtx-3070-ti-ssgi-horizon-search-forms]
tags: [ssgi, gi, horizon-search, gtao, temporal, screen-space, gpu-cost]
---

# SSGI's horizon search as delivered

## Goal

The run `2026-12-24-rtx-3070-ti-ssgi-horizon-search-forms` chose the corrections on a trial. This one measures the code that
is delivered. It differs from the trial's "corrected" form: V is visible arc / open arc (the trial's "1 - lost arc" let 1.3
to 1.8 % of the sky into a place that is closed), and four details were added after a review found that the first version
put a dark halo behind silhouettes and darkened the ground from ~500 m on (graphics doc 13-12 section 18).

## Setup

- The demos: window-less 1280 x 720, `Core/Video/FrameRateLimit` 60, validation layer on, a settings copy, `LightingLane` =
  `ScreenSpace` (`Auto` for the ray-traced lane), exposure pinned, the commands and measures of the two earlier runs of the
  day. Before / after = one application, two builds of the engine's library.
- The planes: the pass's own GLSL (both `ProjectionForm`), compiled by glslc and run on llvmpipe over a synthetic D32 depth
  buffer and its normals, 960 x 540 or 1920 x 1080, 3 slices x 6 steps, 16 m, 2 to 16 frames of noise. V must be 1.
- GPU time: `Core.RendererService.getGPUTimings()`, `default`, 1280 x 720, no frame limit, one instance at a time, launches
  alternated before / after: 6 a side on the RTX 3070 Ti, 5 a side on the UHD 770; the median over the launches.

## Results

`default`, over 255. Step and floor: first picture after an instant turn / the next one.

| | floor, start view | floor, corner view, settled | step | floor above its settled level |
|---|---|---|---|---|
| before | 127.5 to 131.2 | 108.4 to 115.2 | 21.6 / 9.5 | +24.7 / +13.1 |
| after | 149.7 to 150.7 | 151.8 to 152.4 | -0.1 / -0.1 | 0.0 / 0.0 |
| after, `IndirectDiffuse/Intensity` = 1.0 | 165.0 to 166.0 | 166.7 to 167.0 | 0.0 / -0.1 | 0.0 / 0.0 |
| ray-traced lane | 161.2 to 162.0 | 164.7 to 164.8 | -1.1 / -0.4 | -0.3 / -0.3 |

`sponza`, the four poses of the graphics doc 13-12 section 18, frame mean:

| | gallery | roof | vault | arcade |
|---|---|---|---|---|
| before | 29.71 | 89.80 | 32.57 | 54.59 |
| after | 30.68 | 89.92 | 33.87 | 58.64 |
| ray-traced lane | 10.83 | 84.45 | 5.48 | 2.98 |

Left behind by a turn in the court, mean |difference| to the settled picture, first picture / next: before 6.06 / 1.44, after
6.70 / 0.89, ray-traced lane 2.33 / 0.29.

`jungle-ruins content=full-stage`, share of pixels further than 3 levels from the median of their 3 x 3 neighbours, rows
150-190 / 190-250 / 250-400 / 450-700: before 5.53 / 2.19 / 0.55 / 0.10 %, after 5.80 / 2.49 / 0.64 / 0.11 %. Level of the last
three: before 54.7 / 61.2 / 64.5, after 71.8 / 74.8 / 74.9.

The planes, V, mean / minimum:

| Case | before | first version, refused | delivered |
|---|---|---|---|
| floor, camera at 1.7 m, pitch 2 / 5 / 20 | 0.799 / 0.811 / 0.854 | 1.000 / 1.000 / 1.000 | 1.000 / 1.000 / 1.000 |
| its last row under the sky | 0.437 / 0.454 / 0.525 | 0.934 / 1.000 / 0.947 | 1.000 / 1.000 / 1.000 |
| the same row, far plane at 60 m | 0.604 / 0.498 / 0.604 | 0.874 / 0.622 / 0.818 | 1.000 / 0.999 / 1.000 |
| roof edge under the sky, first texel, camera 1.7 / 8 m above | 0.743 / 0.866 | 0.985 / 0.998 | 1.000 / 1.000 |
| wall at 50 m behind an object at 30 m, 0 to 3 texels, 3 x 6 | 0.989 / 0.95 | **0.917 / 0.45** | 1.000 / 1.00 |
| the same, 8 x 32 | 0.989 / 0.96 | **0.740 / 0.53** | 1.000 / 1.00 |
| slope of 5 degrees at 1 / 2 / 4 km | 0.980 / 0.974 / 0.989 | **0.919 / 0.819** / 0.981 | 0.994 / 0.998 / 1.000 |
| slope of 45 degrees at 1 / 2 / 4 km | 0.830 / 0.816 / 0.831 | 0.958 / 0.841 / 0.860 | 0.996 / 0.999 / 1.000 |
| wall facing the camera at 2 km | 0.992 / 0.80 | **0.659 / 0.08** | 1.000 / 1.00 |
| orthographic floor, planes 0 / 100, pitch 90 / 60 / 35 | 0.896 / 0.868 / 0.856 | 1.000 / 0.985 / 0.964 | 1.000 / 1.000 / 1.000 |
| orthographic floor, planes -50 / 100, pitch 90 / 60 / 35 | 0.777 / 0.730 / 0.686 | 1.000 / 0.835 / 0.714 | 1.000 / 1.000 / 1.000 |

Inside a closed box 6 x 6 x 12 m, mean V: before 0.669, delivered 0.705 (0.485 and 0.588 with 16 x 64).

GPU time, ms:

| `SSGIEffect/internal`, median (minimum to maximum) | before | after |
|---|---|---|
| RTX 3070 Ti | 0.730 (0.726 to 0.746) | 0.740 (0.736 to 0.756) |
| UHD 770 | 7.993 (7.968 to 8.031) | 8.560 (8.508 to 8.612) |
| The frame, RTX 3070 Ti | 1.441 (1.429 to 1.455) | 1.442 (1.439 to 1.462) |
| The frame, UHD 770 | 14.880 (14.781 to 14.917) | 15.418 (15.326 to 15.450) |

0 `VUID-`, 0 `[Error]`, exit 0, no shader that fails to compile in every run.

## Observations

- The first version was right on every demo of the acceptance and wrong on a wall 20 m behind an object: no demo shows it,
  a synthetic plane does in a second. The demos alone would have shipped it.
- `sponza`'s closed poses get a little brighter (1 to 4 levels), away from the ray-traced lane: the false occlusion hid part of
  what the search cannot see off the screen.
- In `sponza` most of what a turn leaves behind comes from the bounce, which really depends on what is on the screen.
- NOT verified: Windows, macOS, AMD, the Raspberry Pi; an orthographic camera in a demo; a projection that is not sparse.

## References

- Graphics doc 13-12 section 18; `docs/caution-points.md`, the entry of 2026-12-24.
- Runs `2026-12-24-multi-ssgi-history-after-a-camera-turn`, `2026-12-24-rtx-3070-ti-ssgi-horizon-search-forms`.
