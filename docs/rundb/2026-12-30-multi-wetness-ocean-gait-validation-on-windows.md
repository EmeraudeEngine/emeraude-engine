---
id: 2026-12-30-multi-wetness-ocean-gait-validation-on-windows
title: Windows validation of the wetness of the layered material, of the ocean's pixel detail and of the directional gait blend, on two devices
date: 2026-12-30
kind: validation
machines:
  - hardware: "Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 26H2, MSVC 14.44"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
  - hardware: "the same machine, its Intel integrated GPU"
    os: "Windows 11 26H2, MSVC 14.44"
    driver: "Graphics device: 'Intel(R) RaptorLake-S Mobile Graphics Controller' (Integrated GPU device, vendor 0x8086, device 0xa788), driver 'Intel Corporation' (101.7095), driver version 101.7095, Vulkan 1.4.323."
build: Release
heads:
  projet-alpha: main@3dac184d
  emeraude-engine: develop@f76fbdd3
  emeraude-base: develop@ef0ffa88
  projet-alpha.data: main@00e8d2ec
idle: false
supersedes: []
tags: [validation, windows, materials, layered-material, wetness, ocean, animation, taa, gate, console]
---

# Windows validation of the wetness of the layered material, of the ocean's pixel detail and of the directional gait blend, on two devices

## Goal

Does the push of 2026-12-30 (the wetness of the layered material, `OceanSurfaceParameters::pixelDetailTexels`, the
gait blend by the direction) build under MSVC, pass the base suite and the gate, and answer the same numbers as
Linux on Windows? Run by the Windows peer from a written request; recorded here from its report. The first
launches ran while its gate was running (`idle: false`): no frame rate of this run is a measurement.

## Setup

- The four heads above, every tree reconfigured. MSVC 14.44, `/W4 /WX`.
- Round 1: Release and Debug; the base suite in Release and under MSVC ASan; `GATE_SINCE=HEAD~4 gate.py commit`.
- Round 2, Release, window-less, its own ports, journal, configuration, cache and CEF folders, the settings never
  written; "Insert instance layer "VK_LAYER_KHRONOS_validation"" read on every launch. The testbed's `terrain`,
  `water-world` (`sky=skybox`) and `animation-debug` on the NVIDIA device (lane "RayTracing"); `terrain` and
  `water-world` on the Intel one (lanes resident: ScreenSpace only); `tools/mcp-conformance.py` on `terrain`.

## Results

- Builds: Release 0 error, 0 warning; Debug 0 error, 0 warning.
- Base suite, Release: 23 shards, 3266 passed, 0 failed, 6 skipped, 0 bad exit, 3272 of 3272 ran. Under ASan: 28
  shards, the same counts, 0 sanitizer report.
- Gate, exit 1: cppcheck OK (10 + 28 + 5 TUs, 0 finding), the builds, `touched`, the template guard, the three
  source scans and the base tests OK; include-what-you-use and the clang build N/A; **clang-tidy FAIL**, 21.1.6, 43
  TUs, 17 findings on the changed lines:
  - the 2 kept on purpose (`Renderer.console.cpp:1446`, `VisualConsoleAdapters.cpp:633`);
  - 2 already reported by the round before (`test_AnimationLayers.cpp:137` and `:774` of the foundation,
    `NewDeleteLeaks`);
  - **2 seen only where `unsigned long` is 32 bits wide**: `ViewMatrices2DUBO.hpp:331` and
    `ViewMatricesCascadedUBO.hpp:423`, `bugprone-implicit-widening-of-multiplication-result` on
    `ViewUBOElementCount`;
  - 11 `modernize-use-designated-initializers`: nine in the testbed's `AnimationDebug.cpp`, two in the
    foundation's `test_AnimationGait.cpp`.
  The review list (363 findings on unchanged lines of 89 TUs) was not triaged.
- Runtime: 10 launches, each exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, "Log file closed properly".
- `getSea()`'s `waves` and the five answers of `getLayeredMaterialLayersAt("Grounds/TerrainLayers", 800, y, 1760,
  0, 1, 0, 200, waveHeight)`: equal to Linux's in every value, on both devices (the table of
  `2026-12-30-apple-m6-wetness-ocean-gait-validation`).
- The picture of the shore: the sand is darker along the waterline, in a band which follows the shore; the grass
  in it darkens too.
- **The trail of the temporal anti-aliasing at a low frame rate**, four captures 2 to 3 s apart per case, the pose
  of the item `taa-smears-the-swell-on-a-shore`:

| Device, lane, frame rate | Temporal anti-aliasing on | Off (`PostProcess.disable("TemporalAA")`, the same instance) |
|---|---|---|
| Intel, screen-space, 8 frames per second | hard white stripes in 3 of 4, a smeared foam in the 4th | none in 4 |
| NVIDIA, ray-traced, `FrameRateLimit` 12 (12.6) | the same stripes in 4 of 4 | none in 4 |
| NVIDIA, screen-space, 128 | no stripe, a soft smear in 1 of 4 | — |
| NVIDIA, ray-traced, no limit | no stripe in 2 | — |

  One stripe per position of the waterline, up to about 100 pixels wide at 1280 × 720.
- `water-world`: a sea by day, no repeating ripple pattern, on both devices. On the Intel device the first try gave
  no picture ("No frame was presented within 5000 ms", 20 s after the load, a cold pipeline cache: 46 "Slow
  pipeline creation" lines of 84 to 1314 ms, the gate running); a second launch on the idle machine gave it.
- `animation-debug`: its one picture is dark; the gaits were not judged by eye.
- `mcp-conformance`: "2479 checks passed, 0 failed.", twice (Linux: 2480; macOS: 2479).

## Observations

- **The temporal trail on a shore is a function of the frame rate**: stripes at 8 and 12 frames per second on two
  devices and two lanes, gone with the concept switched off. `FrameRateLimit = 12` reproduces it on any device.
- **A count whose alignments are `unsigned long` is multiplied in 32 bits under MSVC**: clang-tidy sees it only
  there.
- Linux counts one conformance check more than the two other systems; which one is not known.
- Not run: the look of the gaits, `animation-debug` on the Intel device, the Debug application, AMD.

## References

- The items `taa-smears-the-swell-on-a-shore` and `multi-layer-splat-material`; the runs
  `2026-12-29-rtx-3070-ti-layered-material-wetness`, `2026-12-30-rtx-3070-ti-ocean-pixel-detail`,
  `2026-12-30-apple-m6-wetness-ocean-gait-validation`.
