---
id: 2027-01-01-rtx-3500-ada-ground-replaced-200-times
title: "A ground replaced 200 times on Windows, on each lane: the device is kept"
date: 2027-01-01
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@81bb6fc2
  emeraude-engine: develop@17a21ac1
  emeraude-base: develop@913009a7
  projet-alpha.data: main@78388986
idle: true (before the launches: GPU 4 % and 0 %, CPU 6 % and 1 %)
supersedes: []
tags: [validation, ray-tracing, device-lost, scene, ground]
---

# A ground replaced 200 times on Windows, on each lane: the device is kept

## Goal

Does the correction of `2027-01-01-rtx-3070-ti-structure-traced-after-its-geometries-were-freed` hold on the other machine which traces, under Windows?

## Setup

The series of that run: the scene without a sky, its ground replaced 200 times. Release and Debug built incrementally: exit 0, 0 error, 0 warning. The cache folder existed already.

## Results

| Lane | Answer | Exit | `VUID-` | `[Error]` | Device lost |
|---|---|---|---|---|---|
| `Auto` (resident: ScreenSpace + RayTracing, selected: RayTracing) | "alive after 200 replacements 52.2 s", 3936 materials | 0 | 0 | 0 | 0 |
| `ScreenSpace` | "alive after 200 replacements 51.9 s" | 0 | 0 | 0 | 0 |

Both journals end with "Log file closed properly". Debug: `default` started once, exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- The engine of before the correction was not run there: the loss itself was never reproduced on that device. The run proves the absence of a loss, not that this machine had one.
- NOT run: AMD.

## References

- `docs/caution-points.md` § A frame which draws nothing traced the structure of an earlier one.
