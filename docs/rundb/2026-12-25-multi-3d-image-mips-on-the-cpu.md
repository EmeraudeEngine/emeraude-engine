---
id: 2026-12-25-multi-3d-image-mips-on-the-cpu
title: The mip levels of a 3D image computed on the CPU, on macOS and Linux
date: 2026-12-25
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory"
    os: "macOS 27.3.1"
    driver: "'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
  - hardware: "Intel i9-14900K, 128 GB, NVIDIA RTX 3070 Ti 8 GB"
    os: "Debian 13"
    driver: "'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@10693c09
  emeraude-engine: develop@300ef544 + the change under test, uncommitted
  emeraude-base: develop@4dd1a6b + the change under test, uncommitted
idle: true    # Linux, for the timing; not reported for the M6, where nothing was timed
supersedes: []
tags: [clouds, textures, macos, moltenvk]
---

# The mip levels of a 3D image computed on the CPU, on macOS and Linux

## Goal

On macOS the clouds had no billows: MoltenVK squashes the levels of a 3D image blitted by the GPU (`docs/caution-points.md`). The engine
now computes them (`Image::createFromVolume()`). Is the relief back on the M6, is the picture unchanged on NVIDIA, what does it cost?

## Setup

- Picture: `forest`, `sun-effects=false`, opening camera, window-less 1280 × 720, boiling speed 0 on the 7 clouds, exposure pinned (f/16,
  0.008 s, ISO 100), depth of field and TAA off on Linux, one capture. The M6 on the screen-space lane; Linux on both lanes.
- Zone compared: sky and clouds only, x 340-900, y 0-290 (the trees move). Mean absolute difference over the three channels, of 255.
- `forest` and `terrain` again with the validation layer loaded on Linux, `terrain` on the M6.
- Load time: a small program around `PixelFactory::reduceVolume()`, whole chain, one thread, 21 runs, machine at rest (99.5 % idle).

## Results

| Pictures compared | Mean difference |
|---|---|
| M6 before, Linux | 31.50 |
| M6 with the change, Linux with the change | 4.41 |
| M6 with the change, M6 before | 34.20 |
| Linux with the change, Linux before (GPU blit) | 0.06 (0.03 % of the pixels more than 2 apart) |
| Linux, screen-space lane, ray-traced lane | 0.00 |

| Demo | Linux | macOS |
|---|---|---|
| Build | 0 error, 0 warning | 0 error, 0 warning |
| `reduceVolume*` tests | 6 of 6 | 6 of 6 |
| `forest` | exit 0, 7 clouds, 0 `VUID-`, 0 `[Error]` | exit 0, 0 `[Error]` (no layer) |
| `terrain` | exit 0, 32 clouds, 0 `VUID-`, 0 `[Error]` | exit 0, `Clouds ready: 32 of 32`, 0 `VUID-`, 0 `[Error]` |

| Chain computed | Median | Min - max | Bytes, level 0 → whole chain |
|---|---|---|---|
| A cloud, 128 × 69 × 105, 2 channels | 2.91 ms | 2.89 - 3.90 | 1 854 720 → 2 113 078 |
| The detail noise, 32³, 1 channel | 0.06 ms | 0.06 - 0.06 | 32 768 → 37 449 |
| A volume of 128³, 4 channels | 7.88 ms | 7.83 - 8.42 | 8 388 608 → 9 586 980 |

## Observations

- On the M6 the billows are back on the middle and far clouds, and the small far cloud reads as two clouds again, as on NVIDIA.
- **Left: the clouds are a little darker on the M6**, by 7.0 / 6.3 / 5.1 of 255 in R / G / B, an even offset (0.92 once it is removed);
  the sky is the same to 0.3. In linear light, 9 to 14 % less in red, 6 to 10 % less in blue. It is OLDER than this change: the M6 before it,
  against the RTX 3070 Ti with the fault reproduced, was short by 3 to 10 % in red over the same clouds. Not the lighting lane, not the
  clouds' settings (the same on both). Cause unknown.
- Not run: Windows, Debug, AMD, Intel, any timing on the M6.

## References

- `docs/subsystems/vulkan/09-development-patterns.md` § Full image upload; `2026-12-25-multi-medium-volume-family-validation`, where the
  defect was found (the item `moltenvk-3d-image-mips-squashed` it names was closed by this change, the same day).
