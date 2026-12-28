---
id: 2026-12-28-rtx-3070-ti-reflections-at-the-edge-of-the-screen
title: Screen-space reflections cut at the edge of the screen since the reversed depth, before and after the correction
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@4e871bbd
  emeraude-engine: conventional = develop@ac66b091; reversed = develop@4d3fce6b; corrected = develop@4d3fce6b + the correction (not committed)
  emeraude-base: develop@cde7bc5
idle: true for the cost (nothing else ran); false for the pictures
supersedes: []
tags: [reflections, screen-space, depth, ab]
---

# Screen-space reflections at the edge of the screen

## Goal

The macOS peer saw the reflection of the ground cut in teeth on the mirror sphere of `reflexion-debug`. Is it on every OS, where does it come from, what does the correction cost?

## Setup

- `reflexion-debug`, start pose, `--window-less` (1280 x 720, trace at 640 x 360), `Core/Graphics/PostProcessing/LightingLane` = `ScreenSpace` in a settings copy, validation layer loaded for the pictures, off for the cost.
- Cost: the zone `SSREffect/trace`, median of 5 s, one value per launch, launches alternated.

## Results

The sphere (260 x 265 pixels) against the conventional depth:

| | Pixels more than 20 levels apart | Mean difference, levels |
|---|---:|---:|
| Reversed depth | 2 948 | 6.04 |
| Corrected | 104 | 2.85 |

`SSREffect/trace`, ms:

| | Launches |
|---|---|
| Conventional depth | 0.560, 0.565, 0.567, 0.563, 0.554, 0.552, 0.563, 0.554 |
| Reversed depth, with the defect | 0.553, 0.556, 0.562 |
| The cell clamped at every step, size asked to the image, general loop in the reduction | 0.703, 0.708, 0.722 |
| The same, size known, straight reduction | 0.636, 0.634 |
| The pyramid rounded up to whole cells (kept) | 0.570, 0.571, 0.571 |

0 `VUID-`, 0 `[Error]` but the missing audio input.

## Observations

- The defect is not of one OS: the picture of the RTX 3070 Ti shows the same teeth as the one of the Apple M6.
- The fetch out of the image was there before the reversal, and hidden: 0 happened to be the careful answer.
- The two corrected forms give the same sphere (no pixel more than 20 levels apart).

## References

- [Caution points](../caution-points.md) § the reflection of the ground was cut at the edge of the screen; [graphics doc 60](../subsystems/graphics/60-the-reversed-depth-of-the-views.md); [the run of the reversed depth](2026-12-27-rtx-3070-ti-reversed-depth.md).
