---
id: 2026-12-27-apple-m6-flat-meshes
title: A mesh without a thickness is drawn and is solid, on macOS, Apple M6 - and the depth bench before the reversed depth
date: 2026-12-27
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (Debug compiled, not run)
heads:
  projet-alpha: main@93640271
  emeraude-engine: develop@ac66b091
  emeraude-base: develop@cde7bc5
idle: not measured (no timing in this run)
supersedes: []
tags: [validation, flat-mesh, physics, determinism, depth, precision, macos]
---

# A mesh without a thickness is drawn and is solid, on macOS, Apple M6

## Goal

The checks of [the Linux run](2026-12-27-rtx-3070-ti-flat-meshes.md) on macOS, and the depth bench with the conventional depth: the "before" of the reversed one.

## Setup

Release, screen-space lane (the only one there), `--window-less` for the depth bench. The bench counts the share of a pair's pixels which show the panel behind.

## Results

- Builds Release and Debug: 0 error, 0 warning. The foundation's unit tests, Release and ASan / UBSan: 3137 passed, 5 skipped, 0 failed each, 0 report.
- Physics: `ec8025c5e1cd00f1` on the 61 stations; `BenchFlatBall` `c358073d162e198d`, `BenchFlatScaledBall` `fff0e130e8d2b8e3`, `BenchFlatPlate` `e68398bf85cd3981`: the hashes of Linux. The balls rest at
  y = 2.50072789, the plate at y = 0.000512.
- Model viewer: the quads whole and framed, no "published no extents in time".
- `sponza`: 318 instances, 10 494 216 triangles, 454 in the shadows, no hole seen.
- The layer loaded in 5 launches: 0 `VUID-`, 0 `[Error]`, exit 0.

`depth-precision`, 90 instances, eight pictures over four launches, one table, in percent:

| Gap | 1 m | 10 m | 100 m | 500 m | 1 km | 2 km | 5 km | 10 km | 20 km |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 10 m | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 43.0 | 0.0 | 100.0 |
| 1 m | 0.0 | 0.0 | 0.0 | 0.0 | 79.6 | 35.9 | 86.5 | 100.0 | 91.7 |
| 10 cm | 0.0 | 0.0 | 0.0 | 100.0 | 85.0 | 41.8 | 100.0 | 100.0 | 8.6 |
| 1 cm | 0.0 | 0.0 | 32.6 | 47.9 | 100.0 | 61.7 | 14.2 | 100.0 | 100.0 |
| 1 mm | 0.0 | 0.0 | 53.4 | 100.0 | 61.6 | 47.9 | 100.0 | 0.0 | 91.4 |

## Observations

- ⚠️ The bench's tool did not find its own picture: the captures folder of macOS holds a space in its path. Corrected with the reversed depth.
- Not run: clang-tidy, cppcheck, include-what-you-use, the Debug build.

## References

- [Linux](2026-12-27-rtx-3070-ti-flat-meshes.md), [Windows](2026-12-27-multi-windows-flat-meshes.md); graphics doc [60](../subsystems/graphics/60-the-reversed-depth-of-the-views.md).
