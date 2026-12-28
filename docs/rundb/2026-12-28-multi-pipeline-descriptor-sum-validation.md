---
id: 2026-12-28-multi-pipeline-descriptor-sum-validation
title: The descriptors of a pipeline summed and a transmission texture, verified on macOS and Windows
date: 2026-12-28
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
  - hardware: "Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB + Intel RaptorLake-S Mobile Graphics"
    os: "Windows 11, MSVC 14.44"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357. / Graphics device: 'Intel(R) RaptorLake-S Mobile Graphics Controller' (Integrated GPU device, vendor 0x8086, device 0xa788), driver 'Intel Corporation' (101.7095), driver version 101.7095, Vulkan 1.4.323."
build: Release (and Debug builds; functional runs)
heads:
  projet-alpha: main@9feb571
  emeraude-engine: develop@4a29cf5e
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: false (Windows: the launches ran beside the gate's analysers; functional checks only)
supersedes: [2026-12-28-multi-descriptor-set-layout-capacity-validation]
tags: [validation, vulkan, materials, device-limits, moltenvk, transmission, macos, windows]
---

# The descriptors of a pipeline summed and a transmission texture, verified on macOS and Windows

## Goal

On engine `develop@4a29cf5e`: is the material of 16 textures now refused by the engine on the Apple M6, without a
`VUID-`; is any pipeline of the engine refused on the three devices; does a transmission given as a texture draw?

## Setup

As the run it supersedes: Release and Debug builds, `GATE_SINCE=HEAD~1 gate.py commit`, window-less launches with the
validation layer proven inserted. `light-and-shadow-debug` with a crate of 13 to 19 distinct textures (macOS), of 16 and
19 (Windows, both GPUs); the three demos without a crate; two crates whose `Transmission` is the texture
`Grounds/Strip002-height`, with and without `ScreenSpace`.

## Results

**Builds**: macOS Release, Debug and the application's ASan tree; Windows Release and Debug (`/W4 /WX`): exit 0,
0 error, 0 warning each. **Gate**: Windows exit 0; macOS every step OK but `ENV build (clang)` (a missing tree).
clang-tidy 6 TUs, 0 finding on the changed lines; cppcheck 0. Base suite 3137 passed, 5 skipped (macOS), 3133 passed,
6 skipped (Windows), 0 failed.

**Apple M6, the crates** (each: exit 0, the journal closed properly):

| Textures | `ID:VUID-` | `[Error]` | Picture |
|---|---|---|---|
| 13, 14, 15 | 0 | 0 | the crate with its shadow |
| 16 | **0** | 5 | no crate, its shadow on the ground |
| 19 | 0 | 5 | no crate, no shadow (refused by the material) |

At 16, once each:

```
The sets of the pipeline layout 'RenderTargetsInstanceTransformsSSBOLightSetMaterialStandardResource16TexturesBindlessTexturesLayoutPC1:0:76' declare 17 descriptors together where this device accepts 16 (maxPerStageDescriptorSamplers) ! Pipeline layout creation aborted.
Unable to get the pipeline layout of the program 'RenderableInstanceDirectionalLightPass' !
The shader program 'RenderableInstanceDirectionalLightPass' could not be generated: it is not tried again (Core.RendererService.retryFailedPrograms() lifts this).
```

**Windows, the crates**: 16 and 19 textures drawn on the NVIDIA and the Intel GPU, 0 `VUID-`, 0 `[Error]`.

**The three demos without a crate**: exit 0, 0 `VUID-`, 0 `[Error]` on the Apple M6 and on the NVIDIA GPU
(`light-and-shadow-debug` alone on the Intel GPU); no "descriptors together" line anywhere.

**Transmission as a texture** (Apple M6, NVIDIA RTX 3500 Ada): exit 0, 0 `VUID-`, 0 `[Error]`, no "undeclared
identifier"; with `ScreenSpace` the sphere and the ground behind the crate show through an orange pattern, without it
an orange patterned crate.

Captures: 11 added and deleted on macOS, 14 on Windows, each proven by its hash.

## Observations

- Seen, not studied: on the Apple M6 the small animated figure behind the `ScreenSpace` crate does not show through it
  while the sphere does; on Windows the shadow of both transmissive crates looks as dark as an opaque crate's.
- Not run: the other demos on the Apple M6 (their pipelines are unjudged there), a launch without the validation
  layer, the transmission crates on the Intel GPU, AMD.

## References

- Vulkan doc `28-descriptor-set-layout-capacity-and-device-limits.md`; item `material-sampler-budget-on-small-devices`;
  run `2026-12-28-rtx-3070-ti-pipeline-descriptor-sum-and-transmission-texture`.
