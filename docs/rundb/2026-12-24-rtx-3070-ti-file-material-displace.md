---
id: 2026-12-24-rtx-3070-ti-file-material-displace
title: Materials written in a file - displace() against a really moved object, its motion vectors, its bounds, its refusals
date: 2026-12-24
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@13ac22cc
  emeraude-engine: develop@d0fb9727 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@4dd1a6b
idle: true (no build, no gate and no other instance during the series; the exposure is pinned)
supersedes: []
tags: [materials, saphir, displacement, shadows, motion-vectors, bounds, hot-reload, refusals]
---

# Materials written in a file - displace()

## Goal

Is an object moved by `displace()` the picture, with its three kinds of shadow, of the same object really moved? Do its motion
vectors follow it, do its bounds keep it drawn, does its physics stay the one of the geometry, are the wrong definitions refused,
and are parts 3 and 4 unchanged?

## Setup

The bench, the launch line (window-less 1280x720, validation layer proven loaded, own configuration, cache and ports), the scene
(`light-and-shadow-debug`) and the pinned exposure are those of
[the part 3 run](2026-12-24-rtx-3070-ti-file-material-cutout-time-ray-tracing.md). A figure is the mean absolute difference per
channel, out of 255, over every pair of captures. The crates are placed by `addMesh()` at scale 2, z = 3.5.

| Name | `displace()` | `MaxDisplacement` |
|---|---|---|
| `DispLift` | `d.position.y += uAmplitude;`, amplitude 0.8 (1.6 m drawn), at y = 1.2 | 0.8 |
| `DispNone` | none; at y = 2.8 for the comparison | - |
| `DispShake` | `d.position.x += uAmplitude * sin(i.time * 12.0);`, amplitude 0.5 | 0.5 |
| `DispFar`, `FlatFar` | `d.position.x += uAmplitude;`, amplitude 30, placed at x = -59; a crate, a flat quad | 30 |
| `DispFarLie` | the same crate | 0.01 |

Temporal anti-aliasing on for `DispShake` only (`Core/Graphics/PostProcessing/TemporalAA/Enabled`), its decision view by
`TemporalAA/DebugView` = 1. 35 launches: 17 of this lot, 12 of the part 4 series, 6 of the part 3 series.

## Results

35 launches: each exit 0, 0 `VUID-`, journal closed properly.

Displaced (`DispLift`) against really moved (`DispNone`), lane without ray tracing:

| Lights | Displaced / moved | One launch, displaced ; moved | Pixels beyond 4 |
|---|---|---|---|
| all | 0.007 to 0.037 | 0.021 to 0.035 ; 0.008 to 0.035 | 0.15 % |
| sun (cascaded map) | 0.006 to 0.019 | 0.020 ; 0.007 | 0.10 % |
| spot (2D map) | 0.007 to 0.013 | 0.009 ; 0.009 | 0.06 % |
| bulb (cubemap) | 0.000 to 0.001 | 0.001 ; 0.001 | 0.00 % |

Motion vectors, decision view (blue = history reprojected by a motion): 38 to 41 % of the zone of the shaking crate in the four
captures, 0.0 % on the still one. Before the generator enabled the displacement ahead of the velocity outputs: 0 % on both, and
trails behind the crate.

Bounds, against a scene without the object (two captures of it: 0.024): `DispFar` 9.29 to 9.30 (drawn), `FlatFar` 4.08 to 4.10
(drawn), `DispFarLie` 1.00 to 1.01 (culled, its shadow stays on the ground).

Physics, a temporary trace of the boxes the collision model is fitted to (removed since): `DispLift` collision height 1.0111,
visible height 2.6111 (1.0111 + 2 x 0.8).

Live editing of `DispLift`'s file: half the amplitude 6.73; then a version that does not compile 0.021 to 0.025 from the half
one (the last valid version stays); the restored file 0.012 to 0.037 from the first.

Refusals: nine wrong definitions, one reason line each. A surface drawn by a mesh shader (`relief`, its ground given `DispLift` by a
temporary edit, removed since): not drawn, 0 `VUID-`, one line
`The geometry 'ReliefDisplacedGrid' is drawn by a mesh shader: the displacement of the shader material 'P3/DispLift' is not supported there !`

Regression: part 4 glass at 0.6 standard / file 0.007 to 0.035, ray-traced without a block 0.37 to 0.40, at 0.3 3.21 to 3.23;
part 3 rays 0.038 to 0.047 (one launch 0.044 to 0.050); refusals 24, 24 and 68 `[Error]` lines, all as before.

## Observations

- The colour of the decision view follows the SPEED of the pixel: two captures out of four, near the ends of the oscillation, have
  a weak blue (median excess 7 and 30 out of 255, 60 and 81 in the others). Count what exceeds 5, not 40.
- A culled displaced object keeps a shadow. Hypothesis, not proven: the cubemap pass does not cull its casters.
- Not run: a skinned or a wind-blown mesh displaced, an instanced renderable, a multi-layer mesh with one displacing layer, a
  cubemap or render-to-texture view, Windows, macOS, AMD.

## References

- [topic 46](../subsystems/graphics/46-materials-written-in-a-file.md) § *Moving the vertices*;
  item [`saphir-displace-function`](../todo/saphir-displace-function.md).
