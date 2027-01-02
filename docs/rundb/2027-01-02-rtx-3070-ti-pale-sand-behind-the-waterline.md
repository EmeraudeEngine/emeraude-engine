---
id: 2027-01-02-rtx-3070-ti-pale-sand-behind-the-waterline
title: "The pale band of sand behind the waterline: its two causes, before and after"
date: 2027-01-02
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@8614dccb
  emeraude-engine: develop@f5322ecc (before); the same + the change of this run (after)
  emeraude-base: develop@67cebea5
idle: false (pictures only, nothing is read from a clock)
supersedes: []
tags: [layered-material, wetness, ocean, taa]
---

# The pale band of sand behind the waterline: its two causes, before and after

## Goal

Find what draws a pale band of sand behind a wave which draws back, and prove its correction.

## Setup

- The demo `terrain` of the downstream testbed, `forest=false,clouds=false,start-phase=25,day-duration=100000`, window-less 1280 x 720, ray-traced lane, validation layer inserted.
- Free flight at (794.29, 204.00, 1763.57), looking at (803.54, 201.92, 1762.83), exposure pinned at f/8, 0.008 s, ISO 100, `Core/Video/FrameRateLimit` = 12.
- The cause: temporal anti-aliasing off, the scene paused on a wave, the console's live changes still drawn. A temporary probe, removed since, painted red the sand which takes itself for more than 2 cm
  under the surface, and switched the number of evaluations of the displacement, the 8 m cascade, and the flat triangles of the sea's mesh.
- The correction: 18 frozen waves, the former and the new reading on the SAME wave; then running waves, 55 s a side, temporal anti-aliasing on.

## Results

Ruled out first, the band still there without them: reflections, indirect diffuse, ambient occlusion and contact shadows off together; the shadow maps off; the scene paused (so no lag of a frame, no history).

Mistaken sand, in pixels (two frozen waves):

| Evaluations | Wave 59: all cascades | without the 8 m one | the mesh's triangles | Wave 74: all | without the 8 m one | the triangles |
|---|---|---|---|---|---|---|
| 2 (before) | 184 | 99 | 35 | 170 | 30 | 29 |
| 3 | 101 | 36 | 35 | 121 | 30 | 30 |
| 4 (the triangles: 6) | - | 36 | 35 | - | 30 | 30 |

What stays there (30 to 36) is far down the beach, not along the waterline looked at: 0 to 3 pixels beside it.

Before and after, near the eye (rows 330 to 714):

| | Before | After |
|---|---|---|
| Mistaken sand over 18 frozen waves, pixels | 526 | 31 (21 of them sand under water, seen through it) |
| Waves with 60 mistaken pixels or more | 2 | 0 |
| Temporal anti-aliasing on, running: pictures of 111 with a pale sliver of 13 rows or more on the sand | 10 (the longest 24) | 0 (the longest 12; the still texture of the sand alone gives 10) |

Every launch: exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- Both causes had to go: on wave 59 one more evaluation alone left 101 pixels, the cascade alone 99.
- ⚠️ A detector which counted bright strips over the whole shore answered 403 before and 404 after: it counted glints on the far water and tufts on the sand. Only the same wave, read both ways, told the truth.
- With the temporal anti-aliasing at 12 frames per second, fine dotted lines one pixel wide stay on the sand and in the foam, before as after: item `taa-saw-edge-inside-the-water`.
- Not measured: the GPU cost (the number of texture reads is the same, 6), 60 frames per second, macOS, Windows, AMD.

## References

- Graphics docs 63 (§ The wetness which follows the waves) and 45; the runs `2027-01-01-rtx-3500-ada-taa-water-identity-on-a-shore` and `2027-01-01-rtx-3070-ti-taa-water-identity-on-a-shore`.
