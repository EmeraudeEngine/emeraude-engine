---
id: 2026-12-28-rtx-3070-ti-descriptor-set-layout-capacity-and-device-refusal
title: A descriptor set layout of 28 bindings - 16 and 19 textures drawn, the two refusals proven by a probe
date: 2026-12-28
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (the device of the runs) + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@c733d860
  emeraude-engine: "develop@359ee154 + the uncommitted change under test (src/Vulkan/DescriptorSetLayout.{hpp,cpp}, src/Graphics/Material/Abstract.{hpp,cpp}, StandardResource.cpp, ShaderResource.cpp, src/Graphics/IndirectPostProcessEffect.cpp)"
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: true (no build, no gate, no other instance during the launches; functional runs, no timing kept)
supersedes: []
tags: [test-series, vulkan, materials, robustness, descriptor-set-layout, device-limits, fault-injection]
---

# A descriptor set layout of 28 bindings: 16 and 19 textures drawn, the two refusals proven by a probe

## Goal

After the correction decided by the owner ("28 liaisons + refus tracé"): do the materials which ended the application
load and draw, is a material the device cannot bind refused with a trace and no abort, and is the binding beyond the
capacity refused the same way?

## Setup

The scratch store and the launch of the reproduction
(`2026-12-28-rtx-3070-ti-descriptor-set-layout-17th-binding-reproduction`): `light-and-shadow-debug`, Release,
`--window-less`, `VK_LAYER_KHRONOS_validation`, its own configuration, cache and CEF folders, the exposure pinned, a
crate added by `Core.SceneManagerService.addMesh("Bindings/<name>Crate", …)`, 12 s, two pictures. On top of it,
`Core/Graphics/Shader/EnableSourceCodeDump` true in the settings copy: the samplers of the material's set are counted
in the generated fragment shaders (the cache directory is empty at each launch).

| Definition | Texture components |
|---|---|
| `Fifteen` | the fifteen of the reproduction |
| `SixteenPlain` | `Fifteen` and `AmbientOcclusion` |
| `Sixteen` | the sixteen of the reproduction (`Transmission` as a texture, which does not compile: another item) |
| `Many` | `Fifteen` and `AmbientOcclusion`, `Roughness`, `Metalness`, `Height`, four pictures at four repeats (nothing to pack) |

Two probe builds, each removed before the next step (the source back to its content, the tree rebuilt):
- **small device**: inside `DescriptorSetLayout::exceededDeviceLimit()`, the limits copied and set to those of a V3D 7.1
  (24 samplers and 16 sampled images for one stage, 96 and 64 in all, 128 resources for one stage);
- **old capacity**: the test of `declare()` made true from 16 bindings.

## Results

Without a probe (two series: before and after the corrections of the review):

| Definition | Samplers in the material's set (generated GLSL) | Exit code | `VUID-` | `[Error]` | Drawn |
|---|---|---|---|---|---|
| `Fifteen` | 15 | 0 | 0 | 0 | yes |
| `SixteenPlain` | 16 | 0 | 0 | 0 | yes |
| `Many` | 19 | 0 | 0 | 0 | yes |
| `Sixteen` | 16 | 0 | 0 | 12 | no: `'SurfaceTransmissionColor' : undeclared identifier`, the program refused (item `transmission-as-a-texture-does-not-compile`); no abort |

The fullest fragment shader of each launch is `RenderableInstanceSpotLightPassFullFragmentShader`: the material's set
is set 3, and the other sets declare 3 samplers (set 2: one, set 4: two).

Probe "small device":

| Launch | Exit code | `VUID-` | What happened |
|---|---|---|---|
| `SixteenPlain` | 0 | 0 | drawn (16 for one stage is accepted for the set alone) |
| `Many` | 0 | 0 | refused, the five lines below, each once; the journal closed properly |
| `Many` asked three times (two meshes, one direct load), then `Fifteen` | 0 | 0 | the same five lines once; `'Bindings/Fifteen' is loaded` after them |

```
[Error][MaterialStandardResource] The material 'Bindings/Many' declares 19 descriptors where this device accepts 16 (maxPerStageDescriptorSampledImages): it cannot be bound !
[Error][MaterialStandardResource] Unable to create the descriptor set layout for the material 'Bindings/Many' !
[Error][MaterialInterface] Unable to load the material resource 'Bindings/Many' into the GPU!
[Error][ResourceChain] Resource 'Bindings/Many' (MaterialStandardResource) failed to load !
[Error][ResourceChain] The resource 'Bindings/ManyCrate' (MeshResource) fails: its dependency 'Bindings/Many' (MaterialStandardResource) failed.
```

Probe "old capacity":

| Launch | Exit code | `VUID-` | What happened |
|---|---|---|---|
| `Fifteen` | 0 | 0 | drawn |
| `SixteenPlain` | 0 | 0 | refused: the line below, then the four last lines above with its name |

```
[Error][VulkanDescriptorSetLayout] The descriptor set layout 'MaterialStandardResource16Textures' already holds 28 bindings: binding #16 is refused !
```

(The figure printed is the constant, not the probe's 16.)

Captures: 24 added by the twelve launches, 24 deleted (each proven by its hash), the folder back to its 2272 names.

## Observations

- The validation layer was inserted in every launch; no launch left a process behind.
- A refused material is asked again without a second attempt: the resource keeps its failure.
- The third launch of the probe "small device" ran after the corrections of the review (the release of the seat when
  a creation stops): asking the refused material three times, then loading another one, ends properly.
- The device refusal was never produced by a real device: every device at hand accepts over a million descriptors, or
  cannot run the application yet.

## References

- Vulkan doc `28-descriptor-set-layout-capacity-and-device-limits.md`, graphics doc `61-the-family-level-of-the-materials.md`.
- Items `pipeline-layout-descriptor-limits-unchecked`, `transmission-as-a-texture-does-not-compile`.
- The ledger, row of 2026-12-28 (the gate, the independent review).
