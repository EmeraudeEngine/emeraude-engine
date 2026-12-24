---
id: 2026-12-24-multi-llvmpipe-ray-tracing-guard-validation
title: Ray tracing turned off on the llvmpipe versions whose acceleration-structure build writes out of bounds
date: 2026-12-24
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "llvmpipe (LLVM 19.1.7, 128 bits) and (LLVM 19.1.7, 256 bits): Mesa 25.0.7-2+deb13u1, 26.2.8 and 26.3.3; the NVIDIA driver"
  - hardware: "Raspberry Pi 5 Model B Rev 1.1, 4 x Cortex-A76 (arm64), 8 GB"
    os: "Debian 13 arm64"
    driver: "llvmpipe (LLVM 19.1.7, 128 bits), Mesa 26.2.8-1~bpo13+0~rpt1"
build: Release
heads:
  projet-alpha: main@82c34272 (Raspberry Pi: 1c5ea7b)
  emeraude-engine: develop@fa92bcfb + the change under test, PhysicalDevice.hpp and Instance.cpp (Raspberry Pi: b228d57c + the same change)
  emeraude-base: develop@62d4f48 (Raspberry Pi: 02a9700)
idle: false (up to eight instances at a time, 4 to 7 rasterizer threads each)
supersedes: []
tags: [crash, llvmpipe, arm64, vulkan, ray-tracing]
---

# Ray tracing turned off on the defective llvmpipe

## Goal

`PhysicalDevice::hasBrokenAccelerationStructureBuild()` must turn ray tracing off on llvmpipe of Mesa 25.1 to 26.2 without 8 lanes, and
nowhere else; the engine must then run on that device.

## Setup

`--window-less --disable-cef`, caches and a settings copy of their own, the validation layer on; the driver chosen by `VK_DRIVER_FILES`,
its width by `LP_NATIVE_VECTOR_WIDTH`. The cause: `2026-12-24-multi-llvmpipe-acceleration-structure-sort.md`.

## Results

x86_64, runs of 25 to 30 s, closed by `Core.shutdown()`; 0 `VUID-` and 0 `[Error]` everywhere:

| Device | Scene, `LightingLane` | Ray tracing | Exit 0 |
|---|---|---|---|
| Mesa 26.2.8, 128 bits | `default`, `Auto` | turned off, warned | 3 of 3 (before: SIGSEGV 3 of 3) |
| Mesa 26.2.8, 128 bits | `default`, `RayTracing` | turned off, warned | 1 of 1 |
| Mesa 26.2.8, 128 bits | `global-illumination`, `Auto` | turned off, warned | 2 of 2 (before: SIGSEGV 1 of 1) |
| Mesa 26.2.8, 128 bits | `global-illumination`, `RayTracing` | turned off, warned | 1 of 1 |
| Mesa 26.2.8, 256 bits | `default`, `Auto` | on | 2 of 2 |
| Mesa 25.0.7, 128 bits | `default`, `Auto` | on | 1 of 1 |
| Mesa 26.3.3, 128 bits | `default`, `Auto` | on | 1 of 1 |
| NVIDIA GeForce RTX 3070 Ti | `default`, `Auto` | on | 2 of 2 |

The line: `Ray tracing is turned off on 'llvmpipe (LLVM 19.1.7, 128 bits)': its driver (Mesa 26.2.8) writes out of bounds when it builds an
acceleration structure. Mesa 26.3 fixes it.` `PostProcess.getStatus()` answers `Lanes resident: ScreenSpace ONLY`.

The picture (1280 x 720, 20 s after the launch, screen-space lane on both sides), mean absolute difference over 255:

| Scene | 128 bits against 256 bits (26.2.8) | 128 bits against the RTX 3070 Ti |
|---|---|---|
| `default` | 0.032 (max 6) | 0.469 (max 92) |
| `global-illumination` | 0.070 (max 10) | 2.222 (max 18) |

Raspberry Pi 5, one run at a time, 60 s each, the validation layer proven loaded, `LightingLane` at its default:

| Build | Scene | Ray tracing | Result | Scene average |
|---|---|---|---|---|
| before the change | `default` | `Ray tracing extensions detected and enabled` | SIGSEGV (exit 139) after about 2 s | - |
| with the change | `default` | turned off, warned once | exit 0, 3 of 3 | 23.0, 22.7, 22.7 nits |
| with the change | `global-illumination` | turned off, warned once | exit 0, 1 of 1 | 23.1 nits (x86_64: 23.3) |

- 0 `VUID-` in every run. The incremental build: 300 steps, 0 error, 0 warning, 1201 s with 4 jobs.
- 1060 to 1063 `[Error]` lines per run, none from the change: the data files of that checkout were Git LFS pointers (git-lfs not installed),
  so every image, sound and model failed to load; the others are the refusal of the V3D and the missing audio input. The sky of `default`
  is one of those files: its average does not compare with x86_64 (57 nits).

## Observations

- ⚠️ Two instances which take a screenshot in the same second answer the same file name: one picture replaces the other. Stagger the
  captures of parallel runs.
- NOT verified: the pictures of the Raspberry Pi (no screenshot taken, most textures absent); Mesa 25.1 to 26.1 (their numbers fall in the refused range; 26.1.6 crashes in the standalone program), and Mesa 26.3 on arm64.

## References

- `docs/caution-points.md` § *The software device (llvmpipe, Mesa 25.1 to 26.2) writes out of bounds when it builds an acceleration structure
  with 4 lanes*.
