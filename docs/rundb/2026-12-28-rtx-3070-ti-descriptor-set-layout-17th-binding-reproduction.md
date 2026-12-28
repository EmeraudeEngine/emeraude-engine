---
id: 2026-12-28-rtx-3070-ti-descriptor-set-layout-17th-binding-reproduction
title: The 17th binding of a descriptor set layout reproduced - 15 distinct textures drawn, 16 abort the application
date: 2026-12-28
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (the device of the runs) + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
  - hardware: "Raspberry Pi 5, 4x Cortex-A76, 8 GB, VideoCore VII (limits read only, nothing run)"
    os: "Debian 13"
    driver: "V3D 7.1.10.2 (Mesa v3dv), as vulkaninfo names it"
build: Release
heads:
  projet-alpha: main@c733d860
  emeraude-engine: develop@359ee154
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: true (load average 0.4, no build, no gate, no other instance; functional runs, no timing kept)
supersedes: []
tags: [test-series, vulkan, materials, robustness, descriptor-set-layout, device-limits]
---

# The 17th binding of a descriptor set layout reproduced

## Goal

The item `descriptor-set-layout-aborts-at-its-17th-binding` was found by reading. Before any correction: does a
standard material with 16 distinct textures really end the application, where exactly, and does the last count which
fits (15 textures, 16 bindings) still load and draw?

## Setup

A scratch store given by `--add-data-directory=<dir>`: `data-stores/Materials/Bindings/Fifteen.json` and
`Sixteen.json`, and one mesh definition for each (`data-stores/Meshes/Bindings/<name>Crate.json`: the geometry
`Furnitures/Crate`, one layer, `MaterialStandardResource`).

Each definition gives a `Texture` of the store to its components, one DIFFERENT picture each (16 small pictures of
`Grounds/`), `Roughness` and `Metalness` staying values. The albedo is the only map the texture packing takes, alone:
the count of distinct textures is the count of texture components. In order: `Albedo`, `Normal`,
`AutoIlluminationColor`, `ReflectivityMap`, `ClearCoat`, `ClearCoatRoughness`, `ClearCoatNormal`, `Subsurface`,
`Sheen`, `SheenRoughness`, `Anisotropy`, `Iridescence`, `IridescenceThickness`, `SpecularColor`, `VolumeThickness`
(15), and `Transmission` for the sixteenth.

One launch per definition: Release, `--window-less`, `light-and-shadow-debug`, `VK_LAYER_KHRONOS_validation`, its own
configuration, cache and CEF folders, the exposure pinned (f/16, 0.008 s, ISO 100), then
`Core.SceneManagerService.addMesh("Bindings/<name>Crate", "<name>Crate", -1.5, 1.2, 3.5, 2.0)`, 12 s, two pictures.

The limits of the devices: `vulkaninfo` on the two machines.

## Results

| Definition | Distinct textures | Bindings | Exit code | `VUID-` | `[Error]` | What happened |
|---|---|---|---|---|---|---|
| `Fifteen` | 15 | 16 | 0 | 0 | 0 | loaded (`The resource (MaterialStandardResource) 'Bindings/Fifteen' is loaded`), the crate drawn, two pictures, the journal closed properly |
| `Sixteen` | 16 | 17 | -6 (SIGABRT) | 0 | 0 | the line below, right after `The resource 'Bindings/Sixteen' (MaterialStandardResource) has no more dependency to wait for loading`; no picture, the journal not closed |

```
[Fatal][StaticVector] StaticVector::emplace_back: Capacity (16) exceeded!
```

The validation layer was inserted in each launch (`Insert instance layer "VK_LAYER_KHRONOS_validation"`).

A first launch of `Fifteen`, with `Transmission` given as a texture among its 15: exit 0, 0 `VUID-`, 12 `[Error]`
lines, the crate NOT drawn:

```
ERROR: 0:222: 'SurfaceTransmissionColor' : undeclared identifier
[Error][ShaderManagerService] Unable to compile shader 'RenderableInstanceAmbientPassFragmentShader' !
[Error][ShaderGenerator] The shader program 'RenderableInstanceAmbientPass' could not be generated: it is not tried again (Core.RendererService.retryFailedPrograms() lifts this).
The instance is not drawn in this render target; the others keep it.
```

The limits which bound the samplers of the ordinary sets of a pipeline, as `vulkaninfo` prints them:

| Device | `maxPerStageDescriptorSamplers` | `maxPerStageDescriptorSampledImages` | `maxDescriptorSetSamplers` | `maxDescriptorSetSampledImages` |
|---|---|---|---|---|
| NVIDIA GeForce RTX 3070 Ti | 1 048 576 | 1 048 576 | 1 048 576 | 1 048 576 |
| Intel Graphics (RPL-S), Mesa | 402 653 184 | 201 326 592 | 402 653 184 | 201 326 592 |
| V3D 7.1.10.2 (Raspberry Pi 5) | 24 | 16 | 96 | 64 |

Captures: 4 added by the two launches which took pictures, 4 deleted (each proven by its hash), the folder back to
its 2272 names.

## Observations

- **The abort is real and the data decides it**: 16 distinct textures in one definition end the application on the
  thread which finishes the load, with no line that names the material. 15 are drawn.
- **A second defect, found by the first launch**: a `Transmission` given as a TEXTURE never chooses where the
  transmitted light comes from (the value form does), and the generated code reads a name nothing declared. The
  program is refused cleanly, the object is not drawn. Item `transmission-as-a-texture-does-not-compile`.
- **On the smallest device read, the device answers before the engine's capacity**: 16 sampled images for one stage,
  counted over EVERY ordinary set of the pipeline, the engine's own sets included. A material with 15 textures cannot
  be drawn there; a check on the material alone would accept it. The Apple M6 was not read (no `vulkaninfo` there).
- No store material reaches these counts: the fullest binds about eight textures, and none gives a texture to a
  feature map (`ClearCoat`, `Sheen`, `Transmission`...). An imported asset can, through the setters.

## References

- Items `descriptor-set-layout-aborts-at-its-17th-binding`, `transmission-as-a-texture-does-not-compile`.
- `src/Vulkan/DescriptorSetLayout.{hpp,cpp}` (`declare()`), `src/Graphics/Material/StandardResource.cpp`
  (`declareDescriptorSetLayout()`, `parseTransmissionComponent()`), `docs/material-json-format.md`.
