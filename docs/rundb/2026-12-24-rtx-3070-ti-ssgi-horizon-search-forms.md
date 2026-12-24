---
id: 2026-12-24-rtx-3070-ti-ssgi-horizon-search-forms
title: SSGI's horizon search corrected in three places removes the step after a camera turn; a shorter history does not
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "NVIDIA 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@a0511f63 + an uncommitted trial in SSGI.cpp and GIDenoiser.cpp (below)
  emeraude-base: develop@f6567fb
idle: false (pictures - up to four instances at a time, exposure pinned; GPU times - one instance at a time, the CPU not idle)
supersedes: []
tags: [ssgi, gi, horizon-search, gtao, temporal, screen-space]
---

# The forms of SSGI's horizon search

## Goal

The run `2026-12-24-multi-ssgi-history-after-a-camera-turn` found that the history keeps the light of the previous view.
On an open flat floor that light should not depend on the view at all. Which correction removes the step: the horizon
search, or the length of the history?

## Setup

Window-less 1280 x 720, `FrameRateLimit` 60, validation layer on, a settings copy, `LightingLane` = `ScreenSpace`, or
`Auto` for the ray-traced reference (`PostProcess.getStatus()` read on the four scenes of the third table). `default`: the
commands and the step's measure of the earlier run. The other scenes: f/11, 1/250 s, ISO 100 (`jungle-ruins`: 1/62 s).

The trial forms, chosen at launch, all in the horizon pass:

| Name | Change |
|---|---|
| UNIFORM | the slice's direction is uniform around the VIEW VECTOR, then projected to the screen (it was uniform in UV) |
| SNAP | the sample is moved to its texel's centre, at least 1.3 texels away |
| SNAP without a minimum | the attempt of 2026-11-25, rebuilt as a control |
| BILINEAR | the depth is interpolated between the four texels at the sample's UV (nearest when one of them is the sky) |
| MINSTEP | a step is at least one texel long |
| OPEN | V = 1 - mean(open arc - measured arc): the noise of three slices no longer meets the clamp to 1 |
| CAP 10 | the accumulation cap is 10 frames while the camera turns and for 25 frames after |
| MAX 10 | `Denoiser/MaxAccumulation` = 10 all the time |

"Corrected" = UNIFORM + BILINEAR + MINSTEP + OPEN.

## Results

`default`, over 255. Step and floor: first picture after an instant turn / the next one. No indirect diffuse: 162 to 168
by channel, 165 in the mean.

| Form | floor, start view | floor, corner view, settled | step | floor above its settled level |
|---|---|---|---|---|
| today | 127.5 to 131.3 | 108.5 to 115.2 | 23.0 / 9.3 | +24.7 / +13.1 |
| UNIFORM | 141.6 to 145.3 | 128.7 to 138.1 | 3.7 / 1.1 | +5.4 / +2.8 |
| SNAP | 132.4 to 133.1 | 125.0 to 125.9 | 19.2 / 5.2 | +19.6 / +7.2 |
| BILINEAR | 132.4 to 133.5 | 125.0 to 127.0 | 18.1 / 5.5 | +19.7 / +8.3 |
| UNIFORM + SNAP | 148.0 to 149.0 | 148.7 to 149.1 | -2.2 / -1.2 | -1.0 / -0.6 |
| UNIFORM + BILINEAR | 147.3 to 148.0 | 148.7 | -1.7 / -0.5 | -0.1 / 0.0 |
| **corrected** | 149.5 to 150.4 | 151.5 to 151.6 | -0.4 / -0.4 | -0.1 / +0.1 |
| CAP 10 alone | as today | as today | 17.0 / 0.1 | +19.7 / +1.7 |
| MAX 10 alone | 128.7 to 132.4 | 109.7 to 116.5 | 20.1 / -0.2 | +21.0 / +0.2 |
| ray-traced lane | 161.2 to 162.0 | 164.7 to 164.8 | -0.6 / -0.5 | -0.2 / -0.2 |

What is left between the corrected floor and the ray-traced one is `IndirectDiffuse/Intensity` = 0.8, which scales the sky
(item `indirect-diffuse-intensity-scales-the-sky`): at 1.0, UNIFORM + BILINEAR gives 162 to 163.

`sponza`, a turn in the court, mean |difference| to the settled picture, first picture / 0.7 s later: today 6.18 / 1.62;
corrected 5.89 / 1.13; CAP 10 alone 6.33 / 1.44; corrected + CAP 10 5.94 / 0.99; ray-traced lane 2.33 / 0.32.

Against the ray-traced lane, reflections, ambient occlusion and contact shadows off, over the pixels the GI touches:

| Scene | level RT / today / corrected | mean distance to RT, today / corrected | grain RT / today / corrected |
|---|---|---|---|
| `citadel` | 36.5 / 41.6 / 43.3 | 6.00 / 7.03 | 6.09 / 7.14 / 7.32 |
| `relief` | 104.1 / 69.8 / 73.0 | 34.4 / 31.2 | 13.30 / 13.43 / 13.33 |
| `forest` | 66.5 / 58.5 / 58.2 | 13.6 / 13.7 (6.0 without any GI) | 11.44 / 11.35 / 11.31 |
| `terrain` | 19.8 / 11.4 / 11.5 | 9.06 / 8.98 (10.4 without any GI) | 5.85 / 3.14 / 3.14 |

`jungle-ruins content=full-stage`, share of pixels further than 3 levels from the median of their 3 x 3 neighbours:

| Rows | today | the attempt of 2026-11-25 | corrected |
|---|---|---|---|
| 150-190 (far) | 5.62 % | **23.26 %** | 6.31 % |
| 190-250 (far) | 2.29 % | **19.96 %** | 2.50 % |
| 250-400 | 0.54 % | 1.42 % | 0.60 % |
| 450-700 (near) | 0.10 % | 0.10 % | 0.11 % |

Its level there (rows 190-250 / 250-400 / 450-700): 54.7 / 61.2 / 64.5 today, 70.7 / 74.3 / 74.6 corrected, 85.1 / 87.7 /
88.5 without indirect diffuse.

GPU time of `SSGIEffect/internal` (`default`, average of the last reading, launches alternated): today 0.772 and 0.717 ms,
corrected 0.780 and 0.748 ms. Two launches a side: an order of size, not an adopted cost.

0 `VUID-`, 0 `[Error]`, exit 0, no shader that fails to compile in every run.

## Observations

- The step was the horizon search's error, seen twice: V depended on the view. With the three corrections the floor has
  the same light from both views, so the history has nothing wrong to keep.
- UNIFORM carries most of it; it needs one of the two depth corrections beside it.
- A shorter history does not help the first picture after the turn; it only shortens what follows.
- In `sponza` most of what is left comes from the bounce, which really depends on what is on the screen.
- `citadel` moves AWAY from the ray-traced lane by one level: today's error darkened a lane that is too bright there. The
  likely reason, not proven: the search sees neither what is off the screen nor what is beyond its 16 m radius.
- ⚠️ In `jungle-ruins` the ray-traced lane falls back to the screen-space one: `PostProcess.getStatus()` says so, the log
  does not. It is no reference there. Read `getStatus()` before calling a picture "ray-traced".
- The grain that had the snap refused on 2026-11-25 is reproduced by the control and absent from the corrected form.
- NOT verified: Windows, macOS, AMD, an integrated GPU, an orthographic camera, an A/B of the GPU cost with five launches.

## References

- Items `ssgi-history-keeps-the-previous-view-light`, `ssgi-horizon-samples-unprojected-off-their-texel`.
- M. Salm, GT-VBAO (Shadertoy XXGSDd, 2024): the slice direction taken around the view vector for a perspective camera.
  Jimenez et al. 2016 and XeGTAO take it uniform in the image plane.
