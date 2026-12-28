---
id: 2026-12-27-multi-windows-flat-meshes
title: A mesh without a thickness is drawn and is solid, on Windows, RTX 3500 Ada and Intel UHD - and the depth bench before the reversed depth
date: 2026-12-27
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB, on mains"
    os: "Windows 11"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (vendor 0x10de, device 0x27bb), driver 621.47, Vulkan 1.4.357"
  - hardware: "The same laptop, its integrated GPU"
    os: "Windows 11"
    driver: "'Intel(R) RaptorLake-S Mobile Graphics Controller' (vendor 0x8086, device 0xa788), driver 101.7095, Vulkan 1.4.323"
build: Release (Debug compiled, not run)
heads:
  projet-alpha: main@93640271
  emeraude-engine: develop@ac66b091
  emeraude-base: develop@cde7bc5
  projet-alpha.data: f10eeb6
idle: not measured (no timing in this run)
supersedes: []
tags: [validation, flat-mesh, physics, determinism, depth, precision, draw-order, windows, intel]
---

# A mesh without a thickness is drawn and is solid, on Windows, RTX 3500 Ada and Intel UHD

## Goal

The checks of [the Linux run](2026-12-27-rtx-3070-ti-flat-meshes.md) on Windows, and the depth bench with the conventional depth: the "before" of the reversed one.

## Setup

Eleven launches with the validation layer. The integrated GPU ran the depth bench only. The bench counts the share of a pair's pixels which show the panel behind.

## Results

- Builds Release and Debug: 0 error, 0 warning; clang-tidy 0 on the changed lines and cppcheck 0, 8 translation units each. The foundation's unit tests, Release and MSVC ASan: 3133 passed, 6 skipped, 0 failed, 0 report.
- Physics: `ec8025c5e1cd00f1` on the 61 stations; `BenchFlatBall` `c358073d162e198d`, `BenchFlatScaledBall` `fff0e130e8d2b8e3`, `BenchFlatPlate` `e68398bf85cd3981`: the hashes of Linux.
- Model viewer: 12 quads, 13 instances, framed at once. `sponza`: 318 instances (290 before), 28 more at the first level of detail, 56 triangles; the shadows' list 454 on both; no visible difference (0.88 level against 0.93 to 0.97 of noise).
- 0 `VUID-`, 0 `[Error]`, exit 0 on the eleven.

`depth-precision` gave TWO tables on each GPU, changing with the launch. NVIDIA, five launches of six (the table of Linux), then the sixth, in percent:

| Gap | 1 m | 10 m | 100 m | 500 m | 1 km | 2 km | 5 km | 10 km | 20 km |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 10 m | 0 | 0 | 0 | 0 | 0 | 26.6 | 45.9 | 0 | 100 |
| 1 m | 0 | 0 | 0 | 0 | 53.9 | 31.8 | 100 | 100 | 100 |
| 10 cm | 0 | 0 | 0 | 23.6 | 73.1 | 99.8 | 46.8 | 100 | 100 |
| 1 cm | 0 | 0 | 47.4 | 55.2 | 0 | 58.2 | 100 | 100 | 100 |
| 1 mm | 0 | 0 | 50.6 | 100 | 75.2 | 100 | 72.9 | 50.7 | 100 |

| Gap, the sixth launch | 1 m | 10 m | 100 m | 500 m | 1 km | 2 km | 5 km | 10 km | 20 km |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 10 m | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 49.3 |
| 1 m | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 42.1 |
| 10 cm | 0 | 0 | 0 | 0 | 28.6 | 0 | 0 | 0 | 45.3 |
| 1 cm | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 46.4 |
| 1 mm | 0 | 0 | 0 | 0 | 23.2 | 100 | 22.9 | 15.2 | 58.8 |

Intel, two launches of three; the third showed 0 everywhere except 3.3 at 2 km for a gap of 1 m:

| Gap | 1 m | 10 m | 100 m | 500 m | 1 km | 2 km | 5 km | 10 km | 20 km |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 10 m | 0 | 0 | 0 | 0 | 0 | 0 | 99.7 | 22.7 | 100 |
| 1 m | 0 | 0 | 0 | 0 | 0 | 99.9 | 100 | 100 | 100 |
| 10 cm | 0 | 0 | 0 | 0 | 100 | 45.2 | 100 | 100 | 100 |
| 1 cm | 0 | 0 | 2.2 | 100 | 100 | 100 | 100 | 100 | 100 |
| 1 mm | 0 | 0 | 100 | 100 | 100 | 100 | 100 | 22.7 | 100 |

## Observations

- ⚠️ **Two opaque surfaces of equal depth are ordered by an address in memory**: `RenderBatch::createStateSorted()` puts the low bits of the material's address before the distance, and the last one drawn wins an equal depth. The address
  changes with the launch, so does the picture. The bench now shows both orders of a pair.
- Not checked: the Debug build was not launched.

## References

- [Linux](2026-12-27-rtx-3070-ti-flat-meshes.md), [macOS](2026-12-27-apple-m6-flat-meshes.md); graphics doc [60](../subsystems/graphics/60-the-reversed-depth-of-the-views.md).
