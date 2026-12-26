---
id: 2026-12-26-apple-m6-explosion-follows-its-surface
title: The explosion that follows its surface, on Apple M6
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "MoltenVK 1.4.2, com.apple.AGXG18G 363.5.5"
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

# The explosion that follows its surface, on Apple M6

## Goal
Does an explosion find the surface it bursts against (`Scene::surfaceNear()`) on this system as on Linux, and does its compiler build the change?

## Setup
- One launch, headless 1280 x 720, screen-space lane, no CEF, `TemporalAA/Enabled` true, the validation layer proven loaded: `city` (`revenants=0`), then `global-illumination`
  and `physics-debug` loaded in the same run.
- `BlastVolume.detonate(…)` at ten places; the normal read in its answer, expected within 0.05 on each axis. Then eleven pictures at fixed ages (`BlastVolume.hold`).

## Results
Build (AppleClang, arm64): application 161 steps, tests 4 steps, 0 error, 0 warning.

Base suite: 3105 ran, 3099 passed, 5 skipped, **1 failed**, the same in 5 runs of 5: `MathSpace3DCasts.rayAgainstTurnedBoxesAnswersTheFaceOfTheSlabs`,
`castRay(ray->origin, ray->motion, ray->box, hit)` answered false, draw 4128.

| Demo, place | Surface expected and found |
|---|---|
| `city`, five walls (one of them twice) | the wall's normal, 6 of 6 |
| `city`, the road (0.05 of slope) | (0, 1, -0.05) |
| `city`, 10 m above the road, radius 4 m | none |
| `global-illumination`, the ceiling | (0, -1, 0) |
| `physics-debug`, the ground | (0, 1, 0) |

0 `VUID-`, 0 `[Error]`, exit 0. The shapes agree with those of the RTX 3070 Ti (looked at, not measured); the room of `global-illumination` is grey at 900 ms where
the ray-traced lane shows the green of its wall.

## Observations
- ⚠️ The failing test draws its rays with two calls in one expression, whose order each compiler chooses: AppleClang and MSVC drew the same rays, GCC on Linux
  others. The ray of draw 4128 meets the box by the method of the slabs and `castRay()` answers no contact. The same draw on both systems.
- Not run: Debug, a window.

## References
- Graphics doc 50 § *The surface it bursts against*, scenes doc 27 § `surfaceNear()`; emeraude-base source-tree doc 18.
