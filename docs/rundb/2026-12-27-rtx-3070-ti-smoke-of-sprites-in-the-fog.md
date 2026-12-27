---
id: 2026-12-27-rtx-3070-ti-smoke-of-sprites-in-the-fog
title: A smoke of particles in the fog and in the haze, before and after the grid of the air
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@21a45ac6, its data at f10eeb6
  emeraude-engine: develop@48f0048a, then the same with the grid (uncommitted at the time of the run)
  emeraude-base: develop@be18a82
idle: false (other instances ran at times: pictures only, no time measured)
supersedes: []
tags: [particles, smoke, fog, haze, sky]
---

# A smoke of particles in the fog and in the haze

## Goal
Is the smoke still cut along what stands behind it, and does it take the right air at its own distance?

## Setup
Release, `--window-less`, 1280 × 720, screen-space lane unless said, the anti-aliasing on.

- **The fog**: `light-and-shadow-debug particles=smoke`, the pose of the start, the mean of 12 consecutive captures: without fog, with the marched fog, with the closed form (`PostProcess.select(Fog, AtmosphericFogEffect)`). The step across
  a line inside the smoke: the mean of a band each side, the largest of the three channels, in levels of 255.
- **The haze**: `sky-lab targets=true`, a smoke of blended sprites added to the demo for the test alone, beside the white and the black cube at 3, 6 and 9 km. The curve of the image is inverted, the transmittance and the light of the haze
  come from the pair of cubes, the smoke is predicted from them and compared.
- **The panes**: a tinted pane (opacity 0.5) and a glass (transmission 1, index 1.01) stood before the smoke for the test alone, with and without fog, read by eye.
- **The layer**: `light-and-shadow-debug` (`particles=smoke`, both lanes and both fogs; `particles=cutout`), `city` (both lanes, a missile fired), `particles`, `sprite`, `beams`, `citadel`, `forest`, `offscreen-rendering`, `sky-lab`,
  `lighten-marbles`, `reflexion-debug` and `water-world` in the ray-traced lane.

## Results

| Step inside the smoke | Without fog | Marched fog, before | after | Closed form, before | after |
|---|---|---|---|---|---|
| At the horizon | 1.8 | 117.2 | 4.1 | 36.1 | 0.3 |
| At the side of the box, the sky behind | 2.7 | 117.3 | 1.2 | 4.8 | 1.8 |
| At the side of the box, the ground behind | 6.1 | 14.7 | 5.1 | 3.7 | 5.2 |
| At the top of the box | 5.1 | 36.2 | 1.9 | 6.0 | 5.3 |

| Haze, the smoke against its prediction | 3 km | 9 km |
|---|---|---|
| By day, one transmittance (the mean of the three channels) | 0.7 to 1.3 % at every distance | |
| By day, the transmittance of each channel | ± 3.6 % | red − 9.6 %, blue + 11.5 % |
| Against the light, one transmittance | 2.2 to 5.2 % at every distance | |

- The panes: no cut in the smoke behind either of them.
- 0 `VUID-` with the layer loaded, once corrected: the first launch gave 110 `VUID-VkWriteDescriptorSet-descriptorType-04150`, the layout recorded for the new attachment was never set.
- `water-world` ends with two error lines of the audio ("Unable to allocate sources !"), there before the change.

## Observations
- In the first launch of all, with an empty cache of shaders, the smoke is cut as before while the pipelines of the grid are built. Launched again with an empty cache: cut 5.5 s after the load of the scene, right at the next capture, 7.7 s after it. Other processes were running.
- `city`, a missile before the sea: its smoke disappears on the water, before and after the change alike. Item `a-smoke-before-the-sea-disappears`.
- After the correction of two remarks of the analyser and on the heads engine 363d9b72 and projet-alpha e139d5fc, five launches again with the layer (`light-and-shadow-debug` in both fogs, `sky-lab`, `city` in the ray-traced lane, `forest`): 0 `VUID-`, 0 error line.

## References
Graphics doc 58. Run `2026-12-27-rtx-3070-ti-cost-of-the-air-grid`.
