---
id: 2026-12-26-rtx-3500-ada-explosion-follows-its-surface
title: The explosion that follows its surface, on an RTX 3500 Ada under Windows
date: 2026-12-26
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX, 80 GB RAM, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@d9fcc0d6
  projet-alpha.data: main@d4ec38c
  emeraude-engine: develop@d843b17a
  emeraude-base: develop@d47426b
idle: unknown (not reported)
supersedes: []
tags: [validation, explosion, volumetric, ray-cast]
---

# The explosion that follows its surface, on an RTX 3500 Ada under Windows

## Goal
Does an explosion find the surface it bursts against (`Scene::surfaceNear()`) on this system as on Linux, and does its compiler build the change?

## Setup
- One launch, headless 1280 x 720, ray-traced lane, no CEF, `TemporalAA/Enabled` true, the validation layer proven loaded: `city` (`revenants=0`), then `global-illumination`
  and `physics-debug` loaded in the same run.
- `BlastVolume.detonate(…)` at ten places; the normal read in its answer, expected within 0.05 on each axis. Then eleven pictures at fixed ages (`BlastVolume.hold`).

## Results
Build (MSVC 14.44): application 157 steps, 0 error, 0 warning; the base tests the same.

Base suite: 3102 ran, **1 failed**, the same in 3 runs of 3: `MathSpace3DCasts.rayAgainstTurnedBoxesAnswersTheFaceOfTheSlabs`,
`castRay(ray->origin, ray->motion, ray->box, hit)` answered false, draw 4128.

| Demo, place | Surface expected and found |
|---|---|
| `city`, five walls (one of them twice) | the wall's normal, 6 of 6 |
| `city`, the road (0.05 of slope) | (0, 1, -0.05) |
| `city`, 10 m above the road, radius 4 m | none |
| `global-illumination`, the ceiling | (0, -1, 0) |
| `physics-debug`, the ground | (0, 1, 0) |

0 `VUID-`, 0 `[Error]`, exit 0. 23 `[Warning]`, four of them "Slow pipeline creation" (142, 233, 414 and 594 ms, cache MISS, an empty cache folder; not placed in time
against the explosions). The pictures agree with those of the RTX 3070 Ti (looked at, not measured).

## Observations
- ⚠️ The failing test draws its rays with two calls in one expression, whose order each compiler chooses: AppleClang and MSVC drew the same rays, GCC on Linux
  others. The ray of draw 4128 meets the box by the method of the slabs and `castRay()` answers no contact. The same draw on both systems.
- Not run: the Intel UHD, the screen-space lane, a window, Debug.

## References
- Graphics doc 50 § *The surface it bursts against*, scenes doc 27 § `surfaceNear()`; emeraude-base source-tree doc 18.
