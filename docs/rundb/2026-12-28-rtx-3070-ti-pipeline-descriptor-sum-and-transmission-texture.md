---
id: 2026-12-28-rtx-3070-ti-pipeline-descriptor-sum-and-transmission-texture
title: The descriptors of a pipeline summed against the device's limits, and a transmission given as a texture
date: 2026-12-28
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (the device of the runs) + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA GeForce RTX 3070 Ti, driver NVIDIA 620.70.10"
build: Release
heads:
  projet-alpha: main@9feb5710
  emeraude-engine: "develop@f1eb60fb + the uncommitted change under test (src/Vulkan/DescriptorSetLayout.{hpp,cpp}, src/Vulkan/PipelineLayout.cpp, src/Saphir/Generator/Abstract.cpp, src/Graphics/Material/StandardResource.cpp)"
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: true (no build, no gate, no other instance during the launches; functional runs, loose picture comparison)
supersedes: []
tags: [test-series, vulkan, materials, device-limits, transmission, fault-injection]
---

# The descriptors of a pipeline summed against the device's limits, and a transmission given as a texture

## Goal

Two corrections decided by the owner: is a pipeline layout whose sets exceed a limit TOGETHER refused with a trace and
no abort, and does a `Transmission` given as a `Texture` compile and draw on both sources of transmitted light?

## Setup

The launch of `2026-12-28-rtx-3070-ti-descriptor-set-layout-capacity-and-device-refusal` (`light-and-shadow-debug`,
window-less, validation layer inserted, a crate added by the console, 12 s, two pictures), and its scratch store.

- Transmission: five materials, orange albedo, roughness 0.05, automatic reflection, which differ by `Transmission`
  only: value 0; value 1; value 1 with `ScreenSpace`; texture `Grounds/Strip002-height`; the same with `ScreenSpace`.
- Probe build (removed afterwards, the tree rebuilt): the regular limits set to those of a V3D 7.1 (24 samplers and 16
  sampled images for one stage, 96 and 64 in all, 128 resources).

## Results

| Launch | Exit code | `VUID-` | `[Error]` | What the picture shows |
|---|---|---|---|---|
| value 0 | 0 | 0 | 0 | an orange crate |
| value 1, cubemap | 0 | 0 | 0 | a dark crate (the environment) |
| texture, cubemap | 0 | 0 | 0 | the map on the crate: 99.9 % of its 57 640 pixels differ from both pictures above by more than 8 levels |
| value 1, `ScreenSpace` | 0 | 0 | 0 | the scene behind the crate, clear |
| texture, `ScreenSpace` | 0 | 0 | 0 | the scene behind through the map: 98.5 % of 52 901 pixels differ from both |
| the 16 textures of the reproduction, `Transmission` as a texture among them | 0 | 0 | 0 | drawn (12 `[Error]` before) |

Noise between two pictures of one launch: mean 0.23 level, 99th percentile 2.

Probe build:

| Launch | Exit code | `VUID-` | What happened |
|---|---|---|---|
| 15 textures | 0 | 0 | drawn (16 with the directional light pass) |
| value 0 | 0 | 0 | drawn: no pipeline of the scene is refused under these limits |
| 16 textures | 0 | 0 | the five lines below, each once; the journal closed properly |

```
[Error][VulkanPipelineLayout] The sets of the pipeline layout 'RenderTargetsInstanceTransformsSSBOLightSetMaterialStandardResource16TexturesBindlessTexturesLayoutPC1:0:76' declare 17 descriptors together where this device accepts 16 (maxPerStageDescriptorSampledImages) ! Pipeline layout creation aborted.
[Error][LayoutManagerService] The pipeline layout 'RenderTargetsInstanceTransformsSSBOLightSetMaterialStandardResource16TexturesBindlessTexturesLayoutPC1:0:76' is not created !
[Error][ShaderGenerator] Unable to get the pipeline layout of the program 'RenderableInstanceDirectionalLightPass' !
[Error][ShaderGenerator] The shader program 'RenderableInstanceDirectionalLightPass' could not be generated: it is not tried again (Core.RendererService.retryFailedPrograms() lifts this).
[Error][RenderableInstance] Unable to generate the shader program !
```

Without the probe, on the final binary: 16 textures, 19 textures, the 16 with the transmission texture, the texture
with `ScreenSpace`: exit 0, 0 `VUID-`, 0 `[Error]` each.

Captures: 30 added by the fifteen launches, 30 deleted (each proven by its hash), the folder back to its 2272 names.

## Observations

- The refusal was never produced by a real device here; the device where it is real is the Apple M6 (16 samplers for
  one stage), which has not run this head.
- The update-after-bind family of limits was not exercised by a probe.

## References

- Vulkan doc `28-descriptor-set-layout-capacity-and-device-limits.md`, `docs/material-json-format.md` § Optics.
- Item `material-sampler-budget-on-small-devices`; the ledger, row of 2026-12-28.
