---
id: 2026-12-25-rtx-3070-ti-medium-volume-family-on-the-quality-factor
title: The medium volume family on top of the perceptual quality factor, the pictures again
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K, 128 GB, NVIDIA RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: "before: main@c2b16c64; after: the same + the lot, not pushed"
  emeraude-engine: "before: develop@150469d0; after: the same + the lot, not pushed"
  emeraude-base: develop@4dd1a6b
idle: true
supersedes: []
tags: [clouds, volumetric, post-process]
---

# The medium volume family on top of the perceptual quality factor, the pictures again

## Goal

The cloud pass was edited twice at the same time: renamed for its family here, and given the perceptual quality factor in fa1a3d0b
(the steps toward the sun). The two were merged. Does one pixel of a cloud change against the published program?

## Setup

The protocol of [the first run](2026-12-25-rtx-3070-ti-medium-volume-family-clouds-before-after.md), pictures only: two launches of
each binary on `terrain` and on `forest`, alternated, the validation layer loaded and proven on the first of each. The view stands
still at each capture, so the factor is at rest.

## Results

- 8 launches: 0 `VUID-`, 0 `[Error]`, exit 0, every pair of captures taken from the same pose.
- Pixels of the upper half (sky and clouds only) that differ between the two binaries, over the 8 headings of each demo and the
  4 pairs: **0**. In the cloud of `forest`: 0 over the whole picture.
- The pixels that differ are leaves in the wind and the grain of the ground, as many as between two launches of the published binary:

| View | published / published, mean over 255 | new / published, mean over 255 |
|---|---|---|
| `forest`, 8 headings | 0 to 0.0610 | 0 to 0.0615 |
| `forest`, the ground and its trees | 1.5220 | 0.8404 to 1.5603 |
| `terrain`, 8 headings | 0.0046 to 0.0067 | 0.0038 to 0.0062 |
| `terrain`, from 6000 m | 0.0214, 0.0235 | 0.0215 to 0.0240 |

## Not covered

The cost (measured by the first run only), a moving view, Windows, macOS, a window, 2880×1620.

## References

- `docs/todo/fire-and-explosion-volumes.md`, lot 1.
- `docs/subsystems/graphics/47-perceptual-quality-factor.md`.
