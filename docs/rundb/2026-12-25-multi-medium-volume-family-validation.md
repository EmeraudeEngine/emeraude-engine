---
id: 2026-12-25-multi-medium-volume-family-validation
title: The medium-volume family on macOS and Windows
date: 2026-12-25
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory"
    os: "macOS 27.3.1"
    driver: "'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
  - hardware: "Intel i7-13850HX, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11, MSVC"
    driver: "'NVIDIA' (621.47), Vulkan 1.4.357"
  - hardware: "Intel i9-14900K, 128 GB, NVIDIA RTX 3070 Ti 8 GB (the older defects only)"
    os: "Debian 13"
    driver: "'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@10693c09
  emeraude-engine: develop@300ef544
  emeraude-base: develop@4dd1a6b
idle: true
supersedes: []
tags: [clouds, participating-medium, macos, windows]
---

# The medium-volume family on macOS and Windows

## Goal

The clouds became one member of the medium-volume family (item `fire-and-explosion-volumes`, lot 1), proven on Linux. Does it build and
run on the two other systems, with every cloud drawn?

## Setup

A reconfigured Release build, then `gate.py instance`, window-less, 1280 × 720, validation layer loaded and proven:
`forest --options sun-effects=false --wait 20`, `terrain --options day-duration=100000,start-phase=25 --wait 30`. One picture each.

## Results

| | macOS | Windows |
|---|---|---|
| Build | 0 error, 0 warning (336 steps) | 0 error, 0 warning (334 steps) |
| Both demos | exit 0, 0 `VUID-`, 0 `[Error]`, 0 `[Fatal]` | exit 0, 0 `VUID-`, 0 `[Error]`, 0 `[Fatal]` |
| `forest` | `Clouds ready: 7 of 7` | `Clouds ready: 7 of 7` |
| `terrain` | `Clouds ready: 32 of 32` | `Clouds ready: 32 of 32` |

No straight box edge in the four pictures.

Three defects were seen on the clouds of `forest`: dots of about one pixel on the small far cloud (macOS), a comb a few pixels wide along
the lower right edge of the nearest cloud and faint contour bands in its grey underside (Windows). All three are OLDER than this lot: on
the RTX 3070 Ti, same opening view, the build of engine 88be56df shows them as the build of this lot does. Dots, mean difference to the
four neighbours over the small cloud, of 255, five pictures each: 1.82 to 1.88 before, 1.82 to 1.85 after.

## Observations

- The clouds do not look the same on the two GPU makers: billows on NVIDIA, almost none on the M6, with the same cloud settings. Items
  `moltenvk-3d-image-mips-squashed` (the cause) and `cloud-detail-noise-implicit-mip`.
- Not run: Debug, the windowed mode, AMD, Intel, any cost. No picture was compared with an older build on macOS or Windows.

## References

- `docs/static-analysis-ledger.md`, the row of the lot; `2026-12-25-rtx-3070-ti-medium-volume-family-clouds-before-after` and
  `2026-12-25-rtx-3070-ti-medium-volume-family-on-the-quality-factor` (its Linux proofs).
