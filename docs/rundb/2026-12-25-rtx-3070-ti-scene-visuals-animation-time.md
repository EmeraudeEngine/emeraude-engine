---
id: 2026-12-25-rtx-3070-ti-scene-visuals-animation-time
title: The flipbook of a sea moves again once the scene publishes its own visuals
date: 2026-12-25
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@f013436e
  emeraude-engine: develop@3fa79056 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@0d933b0
idle: false for `liminal` (a windowed instance ran beside it), true for `terrain`
supersedes: []
tags: [scenes, animation, sea]
---

# The flipbook of a sea moves again once the scene publishes its own visuals

## Goal

Whether the waves of a `BasicSeaResource` move, before and after `Scene::publishStateForRendering()` publishes `m_sceneVisualComponents`.

## Setup

`--window-less` (1280×720), ray-traced lane, exposure pinned, the perceptual quality factor held at 1, free flight, the camera still. Four captures about two seconds
apart, mean absolute difference of the lower half of the picture between one and the next (of 255). `terrain` with
`day-duration=100000,start-phase=25,forest=false,clouds=false`, the camera 12 m above the sea at (4500, 6000), looking along +X; `liminal` from its starting place.

## Results

| Scene | Before (3fa79056) | After |
|---|---|---|
| `terrain` | 0.003, 0.003, 0.003 | 5.449, 5.872, 5.239 |
| `liminal` | 0.024, 0.040, 0.036 | 0.892, 1.034, 0.997 |

`terrain` after: validation layer loaded, 0 `VUID-`, exit 0. The other three ran without the layer.

Checked again on develop@5ef4099a + the same working tree (base develop@aa9b811, projet-alpha main@46adbd9f): `terrain` 5.447, 5.801, 5.378; `liminal` 0.846, 0.728, 0.665, the validation layer
loaded, 0 `VUID-`.

## Observations

- The defect has no message in the log. It dates from the animation time moved to the render state slots (2026-11-16), from reading the history; no build of before that
  date was run.
- Not covered: an animated background or ground (no demo has one).

## References

- `docs/caution-points.md` § *the flipbooks of the scene's own visuals stood still*, scenes topic 12.
