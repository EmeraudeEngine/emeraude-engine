---
id: 2026-12-28-multi-descriptor-set-layout-capacity-validation
title: A descriptor set layout of 28 bindings and the device refusal, verified on macOS and Windows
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
  emeraude-engine: develop@f1eb60fb
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: false (Windows: the launches ran beside the gate's analysers; functional checks only)
supersedes: []
tags: [validation, vulkan, materials, device-limits, moltenvk, macos, windows]
---

# A descriptor set layout of 28 bindings and the device refusal, verified on macOS and Windows

## Goal

Does engine `develop@f1eb60fb` compile and run on the two other OS, and what do their devices do with the materials of
16 and 19 distinct textures?

## Setup

Each machine: Release and Debug builds, `GATE_SINCE=HEAD~1 gate.py commit`, then window-less launches with the
validation layer proven inserted: `light-and-shadow-debug`, `relief`, `sky-lab`, and `light-and-shadow-debug` with a
crate of 16 then 19 distinct textures added by the console (the definitions of the Linux run).

## Results

**Builds**: macOS Release, Debug and the application's ASan tree, Windows Release and Debug (`/W4 /WX`): exit 0,
0 error, 0 warning each.

**Gate**: Windows exit 0, every step OK or N/A; macOS every step OK but `ENV build (clang)` (a missing tree, replaced by
the ASan build above). clang-tidy 7 TUs, 0 finding on the changed lines; cppcheck 0. Base suite: 3137 passed, 0 failed,
5 skipped (macOS); 3133 passed, 0 failed, 6 skipped (Windows). macOS `-fsyntax-only -Wdocumentation -Werror`: 22 units,
0 failed.

**The three demos**: exit 0, 0 `VUID-`, 0 `[Error]`, the journal closed properly, on both.

**The crates**:

| Device | 13, 14, 15 textures | 16 textures | 19 textures |
|---|---|---|---|
| NVIDIA RTX 3500 Ada | — | drawn, 0 `VUID-`, 0 `[Error]` | drawn, 0 `VUID-`, 0 `[Error]` |
| Intel RaptorLake-S Mobile | — | drawn (16 samplers in set 3 of the generated GLSL) | drawn (19) |
| Apple M6 | drawn, 0 `VUID-`, 0 `[Error]` | **1 `VUID-`, 6 `[Error]`, exit 0: no crate, its shadow on the ground** | refused as designed, 5 `[Error]`, exit 0, no crate, no shadow |

Apple M6, 16 textures:

```
[VK][VALIDATION][ERROR][ID:VUID-VkPipelineLayoutCreateInfo-descriptorType-03016 #1451322977]
vkCreatePipelineLayout(): max per-stage sampler bindings count (17) exceeds device maxPerStageDescriptorSamplers limit (16).
Unable to create a pipeline layout : VK_ERROR_VALIDATION_FAILED_EXT !
The pipeline layout 'RenderTargetsInstanceTransformsSSBOLightSetMaterialStandardResource16TexturesBindlessTexturesLayoutPC1:0:76' is not created !
The shader program 'RenderableInstanceDirectionalLightPass' could not be generated: it is not tried again (Core.RendererService.retryFailedPrograms() lifts this).
```

Apple M6, 19 textures:

```
The material 'Bindings/Many' declares 19 descriptors where this device accepts 16 (maxPerStageDescriptorSamplers): it cannot be bound !
```

**Limits of the Apple M6** (a scratch program through the application's loader): `maxPerStageDescriptorSamplers` 16,
`maxPerStageDescriptorSampledImages` 256, `maxDescriptorSetSamplers` 80, `maxDescriptorSetSampledImages` 1280,
`maxPerStageResources` 287, `maxPerStageDescriptorUniformBuffers` 31, `maxDescriptorSetUniformBuffers` 155,
`maxPerStageDescriptorStorageBuffers` 31, `maxPerStageDescriptorStorageImages` 256, `maxBoundDescriptorSets` 8,
`maxPerStageDescriptorUpdateAfterBindSamplers` 500000, `maxPerStageDescriptorUpdateAfterBindSampledImages` 1000000.

Captures: 9 added and deleted on macOS, 12 on Windows, each proven by its hash.

## Observations

- The sum over a pipeline is reached on a real device: the Apple M6, at 16 textures.
- On the Intel GPU, a picture taken 12 s after the crate was added, pipelines not cached, showed it without its ground
  shadow; with the cache filled the picture is settled at 12 s. Read as a picture taken too early.
- Not run: the validation layer off on macOS (what MoltenVK does alone with 17 is unknown), a pass adding 3 samplers
  there, ThreadSanitizer, AMD.

## References

- Vulkan doc `28-descriptor-set-layout-capacity-and-device-limits.md`; item `material-sampler-budget-on-small-devices`.
