---
id: 2026-12-27-apple-m6-fire-in-the-reflections
title: The flames and the explosions in the reflections on macOS, their picture and their cost, Apple M6
date: 2026-12-27
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), Vulkan 1.3.357"
build: Release
heads:
  projet-alpha: main@f9176aa7
  projet-alpha.data: main@4972705
  emeraude-engine: develop@ca76ba5e
  emeraude-base: develop@097b784
idle: true (no build, no other instance; load 1.6 to 2.3 before each launch, a terminal at 14 to 16 % of a core)
supersedes: []
tags: [validation, explosion, flame, volumetric, reflections, cost]
---

# The flames and the explosions in the reflections, on Apple M6

## Goal
Do the volumes marched along the reflected rays compile and draw on Metal, in the screen-space lane? Is the picture the one of Linux, and what does it cost?

## Setup
`--window-less` (1280 x 720), lane `ScreenSpace` (read back), GPU profiler on. With the validation layer: `light-and-shadow-debug` (`mirror-ground=true`, a barrel of 1.2 m held at 60, 200 and
400 ms), the same with `Core/Graphics/PostProcessing/Combustion/ReflectionsEnabled` at false, `game-logic` (mirror ground, its wood fire), `city` (`revenants=0`, a barrel of 3 m held at 70 ms
beside the car). Times: without the layer, no vertical synchronization, no frame limit, 12 s after the load, no screenshot in those launches; three reads 2.5 s apart, one launch per side.

## Results
Release 320/320, 0 error, 0 warning. Four runs with the layer loaded: 0 `VUID-`, 0 error line, no Metal compile error, exit 0. 30 slow pipelines, on the first launch only.

Pictures: the explosion upside down in the floor, same shape and colour, soft edges, no dot, no halo; the flame too; the flash in the lower windows of the street, nothing around the car. With
the setting off, no reflection, and the rest of the picture is the same.

| Age | `reflected` | `full`, on | `full`, off | Frame, on | Frame, off |
|---|---|---|---|---|---|
| 60 ms | 0.137, 0.151, 0.123 | 2.04, 2.04, 2.04 | 2.39, 2.36, 2.38 | 17.10, 17.22, 17.15 | 16.78, 16.76, 16.84 |
| 200 ms | 0.313, 0.291, 0.303 | 2.61, 2.62, 2.68 | 2.94, 3.06, 3.06 | 17.87, 17.93, 17.93 | 17.49, 17.64, 17.54 |
| 400 ms | 0.307, 0.322, 0.271 | 3.20, 3.18, 3.15 | 3.67, 3.59, 3.67 | 18.61, 18.65, 18.61 | 18.20, 18.14, 18.11 |

Memory footprint at the end: 1272 MB on, 1265 MB off (peak 2018 / 2006).

## Observations
- The frame costs 0.3 to 0.5 ms more with the reflections.
- `full` reads 0.3 to 0.5 ms LOWER with them, though its work does not change. Not explained; one launch per side: no gain is read in it.
- A vertical band with sharp edges in the direct smoke, where a trunk stands behind it, the setting on or off. Not of this lot, seen on Linux too: the fog of the scene is applied after the smoke, at
  the depth of what stands behind (item `fog-takes-the-smoke-for-its-background`).
- Not run: the explosion behind the camera, the daylight.

## References
Graphics doc 53; run `2026-12-27-rtx-3070-ti-fire-in-the-reflections`.
