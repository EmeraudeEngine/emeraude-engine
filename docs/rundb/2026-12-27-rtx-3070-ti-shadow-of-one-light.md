---
id: 2026-12-27-rtx-3070-ti-shadow-of-one-light
title: The shadow of one light switched off and on at runtime - its map, the picture, a light moved meanwhile
date: 2026-12-27
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads (36 MB of L3), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@e139d5fc
  emeraude-engine: develop@363d9b72 + the lot this run verifies, not committed at the time of the run
  emeraude-base: develop@be18a82 + the lot this run verifies, not committed at the time of the run
idle: false (functional runs, up to two instances side by side; no figure here is a duration)
supersedes: []
tags: [shadows, lights, console, csm, volumetrics]
---

# The shadow of one light switched off and on at runtime - its map, the picture, a light moved meanwhile

## Goal

Does `<Light>.setShadowCasting()` take away the shadow of that light alone, in the three lighting lanes, does its map stop being drawn, and does the
picture come back when the light casts again, a move in between included?

## Setup

- `--window-less` (1280×720), validation layer loaded (`Insert instance layer` line), exposure pinned (f/8, 0.004 s, ISO 100), quality factor held at 1.
- A figure is the mean absolute difference per channel out of 255 over the whole picture, then the share of the pixels beyond 8 levels. "Noise" is two captures
  without a change in between.
- Draws of a map per second: growth of its `samples` in `Core.RendererService.getGPUTimings()` over 1.5 s.
- `light-and-shadow-debug` (a classic sun, a bulb, a spot), `terrain` (a cascaded sun, then a classic one) in a pause, `basic-scenery` (a point light on a moving node).

## Results

**`light-and-shadow-debug`**, one launch per lane:

| | noise | sun off | sun back | bulb off | bulb back | spot off | spot back |
|---|---|---|---|---|---|---|---|
| ray-traced lane | 0.068, 0.00 % | 3.438, 5.49 % | 0.040, 0.00 % | 0.185, 0.01 % | 0.105, 0.01 % | 0.561, 0.96 % | 0.107, 0.00 % |
| screen-space lane | 0.093, 0.00 % | 3.491, 5.68 % | 0.126, 0.01 % | 0.194, 0.01 % | 0.120, 0.03 % | 0.597, 0.99 % | 0.099, 0.01 % |
| lane `None` | 0.102, 0.03 % | 3.536, 5.52 % | 0.133, 0.00 % | 0.194, 0.06 % | 0.060, 0.00 % | 0.587, 1.01 % | 0.125, 0.03 % |

The pictures were looked at: only the shadow of the chosen light goes. Each map is drawn 139 times a second; the map of the light switched off 0, the two others 156 to 188, then 139
again. The shafts of the fog left of the trunk: level 30.67, 31.68 with the sun's shadow off, 30.67 back.

**`terrain`, in a pause, screen-space lane**:

| | noise | off | back | draws per second, before / off / back |
|---|---|---|---|---|
| cascaded sun | 0.043, 0.00 % | 14.253, 37.31 % | 0.364, 0.19 % | 25 / 0 / 27 |
| classic sun | 0.351, 0.15 % | 11.766, 33.41 % | 0.600, 0.17 % | 17 / 0 / 17 |

**A point light moved while it casts no shadow** (`basic-scenery`, in a pause: put at P, shadow off, put at Q, shadow on, against the same light brought to Q with its shadow):
noise 0.045, 0.00 %; shadow off at Q against the reference 4.557, 29.73 %; **shadow on again at Q against the reference 0.087, 0.00 %**.

**Refusals**: an unknown entity answers its message. 0 `VUID-` in every run, one `[Error]` line (no audio input device with the sound sent nowhere).

**On top of the air of the sprites** (engine fffb4414, a smoke in the marched fog, `light-and-shadow-debug particles=smoke`, both lanes; the smoke moves, hence the noise): noise 1.016 and 1.001, sun off 4.390
(8.79 %) and 4.841 (10.89 %), sun back 0.957 and 0.947; the sun's map 0 draw a second while off, the two others go on. The pictures were looked at: the shadow goes on the ground, on the palm and in the smoke, and comes back. The table's figures without
the smoke, read again on that tree: sun off 3.439 and 3.490, bulb 0.177 and 0.177, spot 0.569 and 0.619, noise 0.089 and 0.098. 0 `VUID-` in the four launches.

## Observations

- ⚠️ Compared while the clouds and the wind move, `terrain` differs from itself by 6.6 to 7.8: its figures mean something in a pause only.
- `getGPUTimings()` resets with the word `'reset'`; a number is not a reset. A first version of this test showed three maps drawn for that reason.
- Not run: a `LineLight` (it has no such command), macOS, Windows, AMD.

## References

- `docs/shadow-mapping.md` § *The shadow of ONE light switched at runtime*; `docs/ai-runtime-control.md`.
- `2026-12-24-rtx-3070-ti-directional-light-one-uniform-block`.
