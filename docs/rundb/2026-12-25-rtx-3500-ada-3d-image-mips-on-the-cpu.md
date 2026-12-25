---
id: 2026-12-25-rtx-3500-ada-3d-image-mips-on-the-cpu
title: The mip levels of a 3D image computed on the CPU, on Windows
date: 2026-12-25
kind: validation
machines:
  - hardware: "Intel i7-13850HX, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11, MSVC 14.44"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@f013436e
  emeraude-engine: develop@e642f6cd
  emeraude-base: develop@0268bc6
idle: false    # not reported; nothing was timed
supersedes: []
tags: [clouds, textures, windows]
---

# The mip levels of a 3D image computed on the CPU, on Windows

## Goal

`2026-12-25-multi-3d-image-mips-on-the-cpu` left Windows out. Does the published change build and run there, and are the clouds the same?

## Setup

An incremental rebuild after a reconfiguration, then the two demos, validation layer loaded: `forest` (`sun-effects=false`, wait 20) and
`terrain` (`day-duration=100000,start-phase=25`, wait 30). One picture each, compared with the picture of the same command at engine
300ef544 (`2026-12-25-multi-medium-volume-family-validation`). Mean absolute difference, of 255.

## Results

| | |
|---|---|
| Build | 0 error, 0 warning (301 steps) |
| `reduceVolume*` tests | 6 of 6 |
| `forest` | `Clouds ready: 7 of 7`, 0 `VUID-`, 0 `[Error]`, exit 0 |
| `terrain` | `Clouds ready: 32 of 32`, 0 `VUID-`, 0 `[Error]`, exit 0 |

| Zone compared | Mean difference |
|---|---|
| `forest`, upper half | 0.50 |
| `forest`, whole picture (the trees move) | 1.20 |
| `terrain`, three cloud areas | 0.5 to 0.6 |
| `terrain`, sky / ground | 0.5 / 0.9 |

## Observations

- The clouds look as before: the billows are there; the faint bands on the nearest cloud of `forest` too (older, see the family's run).
- ⚠️ One capture of each side, no noise floor measured, and other changes lie between the two engine versions: the differences bound the
  change, they do not isolate it.
- Not run: the rest of the base suite, Debug, the analysers, Intel, any cost.

## References

- `docs/caution-points.md` § *on macOS a blitted mip chain of a 3D image is squashed into its first half*.
