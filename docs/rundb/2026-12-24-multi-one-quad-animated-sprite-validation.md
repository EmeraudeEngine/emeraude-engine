---
id: 2026-12-24-multi-one-quad-animated-sprite-validation
title: The one-quad animated sprite and its shadows on macOS and Windows
date: 2026-12-24
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory"
    os: "macOS 27.3.1, Xcode 27.3, Apple clang 21.0.0"
    driver: "'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
  - hardware: "Intel i7-13850HX, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11, MSVC"
    driver: "'NVIDIA', driver version 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@407e4be
  emeraude-engine: develop@d23e3f59
  emeraude-base: develop@4dd1a6b
idle: false
supersedes: []
tags: [sprite, shadow, ray-tracing]
---

# The one-quad animated sprite and its shadows on macOS and Windows

## Goal

An animated sprite is one quad since 2026-12-24, its frame given by the vertex stage in every pass. Is it still animated, and do its
shadows follow its pose, on the two other systems?

## Setup

`sprite`, `light-and-shadow-debug`, `game-logic`, `water-world`, window-less, validation layer loaded and proven. Then the animated
sprite of `light-and-shadow-debug` (the pinup), one light at a time. macOS: screen-space lane (no ray tracing there). Windows: both lanes.

## Results

| | macOS | Windows |
|---|---|---|
| Build, Release and Debug | 0 error, 0 warning | 0 error, 0 warning |
| The four demos | exit 0, 0 `VUID-`, 0 `[Error]`, 0 `Unable to compile shader` | exit 0, 0 `VUID-`; one `[Error]` in `water-world`, `[Ambience] Unable to allocate sources !`, with the audio disabled |

macOS, six captures per light, ground pixels changed in the shadow zone when the pose changes: sun up to 279, spot 598 to 606, bulb 41 to
55; plain ground 0 to 2; two captures with the same pose, 0 to 2. One pair under the sun changed the sprite by 470 pixels and its
shadow by 8 to 9 only.

Windows, correlation between the changes of the sprite and those of its shadow:

| Lane | Sun | Spot | Bulb |
|---|---|---|---|
| Screen space | 0.97 | 1.00 | 0.99 |
| Ray tracing | 0.99 | 1.00 | 0.96 |

## Observations

- Not a performance run: several instances ran at once on macOS.
- Not run: the ray-traced lane on macOS, the windowed mode on macOS, the Debug binaries at run time, AMD.

## References

- `docs/static-analysis-ledger.md`, the row of the lot (its Linux proof).
