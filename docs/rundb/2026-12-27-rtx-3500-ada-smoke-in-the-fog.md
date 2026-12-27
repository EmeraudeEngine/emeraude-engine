---
id: 2026-12-27-rtx-3500-ada-smoke-in-the-fog
title: The smoke of an explosion and a cloud laid by the fog at their own distance on Windows, RTX 3500 Ada
date: 2026-12-27
kind: ab
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 621.47, Vulkan 1.4.357"
build: Release (Debug compiled, not run)
heads:
  projet-alpha: main@e2059a29 ("after"), main@f9176aa7 ("before")
  projet-alpha.data: main@4972705
  emeraude-engine: develop@87e7ae92 ("after"), develop@9cf1c17a ("before")
  emeraude-base: develop@7bc5c92
idle: true (before the two cost launches: processor at 2 and 6 %, GPU at 1 and 2 %)
supersedes: []
tags: [explosion, clouds, fog, participating-medium, ab]
---

# The smoke of an explosion and a cloud laid by the fog, on RTX 3500 Ada

## Goal
Does the lot compile with MSVC? Is the picture the one of Linux with both fogs and on both lanes, and what does it cost?

## Setup
`light-and-shadow-debug`, `--window-less` (1280 x 720), a barrel of 1.2 m held at 200 ms, the views and the commands of the run `2026-12-27-rtx-3070-ti-smoke-in-the-fog`. Three launches for the
pictures: `cloud=true`, without the cloud, without the cloud on the build of before. The cost: no layer, profiler on, no vertical synchronization, no frame limit, ray-traced lane, seen from
(0, 1.7, 3.2), median of three reads 2 s apart, 12 s after the load then 12 s after the hold.

## Results
Build: MSVC 14.44, Release and Debug, 0 error, 0 warning.

The step of brightness at the outline of the trunk, inside the smoke, in levels of 255 (columns 614 to 620 against 630 to 636, rows 185 to 209):

| | With the cloud | Without | Without, before | Linux, after / before |
|---|---|---|---|---|
| Marched fog | 1.2 | 1.1 | 24.1 | 1.1 / 24.0 |
| Closed form | 1.8 | 1.8 | 51.7 | 1.8 / 51.7 |
| No fog | 1.4 | 1.4 | 1.4 | 1.4 |
| Marched fog, screen-space lane | 1.2 | 1.1 | 24.0 | not measured |

GPU time, in ms:

| | Empty scene | Barrel at 200 ms | Before, empty | Before, barrel |
|---|---|---|---|---|
| `VolumetricScatteringEffect` | 0.31 | 0.35 | 0.32 | 0.32 |
| `VolumetricMediaEffect` | no zone | 1.47 | not reported | 1.48 |
| `Frame` | 6.68 | 8.67 | 6.71 | 8.67 |

Validation layer loaded in the three launches of the pictures: 0 `VUID-`, 0 error line, exit 0.

## Observations
- Looked at: no outline is cut in the smoke, the close view included. The cloud is hazed, more in the closed form, without a hard edge.
- The closed form paints the ground at the horizon almost white and stops on a sharp line against the black sky, before and after: it leaves the sky without fog (`skyFogEnabled`).
- Not run: Debug, the Intel UHD, a window, the cost of `AtmosphericFogEffect`, other ages, a flame, anything in motion.

## References
`docs/subsystems/graphics/54-the-media-in-the-fog.md`, run `2026-12-27-rtx-3070-ti-smoke-in-the-fog`.
