---
id: 2026-12-27-apple-m6-smoke-in-the-fog
title: The smoke of an explosion and a cloud laid by the fog at their own distance on macOS, Apple M6
date: 2026-12-27
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), Vulkan 1.3.357"
build: Release (Debug compiled, not run)
heads:
  projet-alpha: main@e2059a29
  emeraude-engine: develop@87e7ae92
  emeraude-base: develop@7bc5c92
idle: true for the timings (load average 1.45 before, a terminal at 9 to 14 % of a core)
supersedes: []
tags: [validation, explosion, clouds, fog, participating-medium]
---

# The smoke of an explosion and a cloud laid by the fog, on Apple M6

## Goal
Does the lot compile and draw on Metal, in the screen-space lane? Is the picture the one of Linux, and what does it cost?

## Setup
`light-and-shadow-debug`, `--window-less` (1280 x 720), a barrel of 1.2 m held at 200 ms, the views and the commands of the run `2026-12-27-rtx-3070-ti-smoke-in-the-fog`, with and without `cloud=true`.
Timings: no layer, profiler on, no vertical synchronization, no frame limit, no screenshot, 12 s after the load, seen from (0, 1.7, 3.2), four reads each.

## Results
Build: Release and Debug, 191 steps each, 0 error, 0 warning.

The step of brightness at the outline of the trunk, inside the smoke, in levels of 255 (columns 614 to 620 against 630 to 636, rows 185 to 209):

| | Without the cloud, two launches | With the cloud | Linux |
|---|---|---|---|
| Marched fog | 1.2, 1.3 | 1.3 | 1.1 |
| Closed form | 1.9, 1.9 | 1.8 | 1.8 |
| No fog | 1.4, 1.4 | 1.5 | 1.4 |

`VolumetricScatteringEffect`: 0.84 ms on the empty scene (0.837 to 0.842), 1.04 with the barrel (1.033 to 1.052). `Frame`: 16.4 then 20.7 ms, the whole explosion included. No "before" was measured: how much
of the 0.20 ms comes from the lot is not known.

Validation layer loaded, 0 `VUID-` in every run, 0 error line in the runs of the protocol.

## Observations
- Looked at: no outline is cut in the smoke, the close view included. The cloud is hazed, more visibly in the closed form, without a hard edge.
- ⚠️ The FIRST launch after the build showed no explosion in its four pictures. Its journal: `detonate` at 0 s, the logic stuck 4.1 s, "What draws the flames and the explosions is ready, 4384 ms after it was asked
  for" at 4.1 s, the pictures from 8.6 to 14.6 s. The explosion lasts 2.8 s: the animation time jumped over it (`docs/caution-points.md`, § *Drawing while the logic stands still*, corrected after this run). `bursts` is no proof that an explosion is visible.
- A dark vertical strip with a straight edge left of the trunk, in the cloud and in the smoke, with both fogs and without any. On Linux too. By the direction of the shadows on the ground, most likely the shadow the trunk
  casts through the smoke; not checked with the sun off.
- Faint concentric rings in the cloud from the close view, with and without fog. On Linux too, once the contrast of the picture is raised. Older than this lot; cause not looked for.
- `PostProcess.getStatus()` asked right after a `select()` can still answer the fallback: the change lands on the next frame.
- Not run: 900 ms, Debug, the cost of `AtmosphericFogEffect`.

## References
`docs/subsystems/graphics/54-the-media-in-the-fog.md`, run `2026-12-27-rtx-3070-ti-smoke-in-the-fog`.
