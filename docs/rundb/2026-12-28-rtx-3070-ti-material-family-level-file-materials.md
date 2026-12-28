---
id: 2026-12-28-rtx-3070-ti-material-family-level-file-materials
title: The materials written in a file moved onto the family level, compared pictures with textures and a displacement, RTX 3070 Ti
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@46a0a6d7
  emeraude-engine: develop@672706f6 ("before"), develop@672706f6 with the family level `Material::Abstract` and the move of `PathResource`, `BeamResource`, `SkyAtmosphereResource` and `ShaderResource`, uncommitted at the time of the run ("after")
  emeraude-base: develop@cde7bc5
idle: true (load average 1.0 at the start and 1.3 at the end, no build, no gate, no other instance; pictures alone, no timing)
supersedes: []
tags: [materials, refactoring, family-level, file-materials, displace, taa]
---

# The materials written in a file moved onto the family level, compared pictures

## Goal
`ShaderResource` loses its own copy of the GPU plumbing and inherits it from `Material::Abstract` (graphics doc
`61-the-family-level-of-the-materials.md`). Its textures are created by `prepareCreation()`, declared and written by
`declareDescriptorSetLayout()` and `writeDescriptorSet()`, its first version is taken by `finishCreation()` and
`releaseCreation()` stops following its files. Does any picture change, as loaded and after parameters are changed
live, with textures, with a `displace()` which reads the block and a texture in the vertex stage, and on instanced
sprites?

## Setup
Two binaries: the build of `develop@672706f6` kept aside ("before"), the build of the working tree ("after"). Two
scenes of the demo `light-and-shadow-debug` (projet-alpha), each launched four times in the order before, after,
before, after, the same script:

```
./projet-alpha --load-demo light-and-shadow-debug [--demo-options particles=cutout] \
  [--add-data-directory=<scratch>/data] --disable-settings-autosave --enable-log=<scratch>/journal.log \
  --config-directory=<scratch>/cfg --cache-directory=<scratch>/cache --cef-cache-directory=<scratch>/cef \
  --enable-remote-console=7780 --enable-mcp=17779 --set-vk-layers=VK_LAYER_KHRONOS_validation --window-less
```

`VK_LOADER_DEBUG=layer` (the layer's insertion read in the log), a copy of the settings (`LightingLane = Auto`), the
texture cache linked. Ten seconds after the load: `Camera.setExposure(Head, Eyes, 16, 0.008, 100)`, the commands
"before", sixteen `Core.RendererService.screenshot()` 0.6 s apart (1280 × 720), the live commands, four seconds,
sixteen more, `Core.shutdown()`.

**The crates.** The added data directory holds two materials, their GLSL files and two meshes (the crate geometry of
the application's data, one layer each):

- `FamilyLevel/Rock`: `"Requires": ["UV", "TangentSpace"]`, a `Color` `Tint`, a `Float` `Rough` (0.6), a `Texture2D`
  (`Woods/Wood010-color_b`, sRGB) and a `NormalMap` (`Woods/Wood010-normal`);
  `s.albedo = texture(uWood, i.uv).rgb * uTint.rgb; s.normal = emNormalMap(uWoodNormal, i.uv); s.roughness = uRough;`
- `FamilyLevel/Wave`: `"Displace"`, `"MaxDisplacement": 0.2`, `"Requires": ["UV"]`, a `Float` `Amplitude` (0.1, at most
  0.2), the same `Texture2D`; `d.position += i.normal * uAmplitude * (0.5 + 0.5 * textureLod(uWood, i.uv, 0.0).r);`
  (no time: the picture stands still).

Before the first series: `Core.SceneManagerService.addMesh("FamilyLevel/CrateRock", "RockCrate", -1.5, 1.2, 3.5, 2.0)`,
`addMesh("FamilyLevel/CrateWave", "WaveCrate", 1.5, 1.2, 3.5, 2.0)`, eight seconds. Live
(`Core.RendererService.`): `setShaderMaterialParameter("FamilyLevel/Rock", "Tint", "[1, 0.35, 0.3, 1]")`,
`setShaderMaterialParameter("FamilyLevel/Rock", "Rough", 0.15)`,
`setShaderMaterialParameter("FamilyLevel/Wave", "Amplitude", 0.2)`.

**The particles.** `particles=cutout`: the instanced sprites of the demo, drawn with the store's `Debug/ParticleRing`
(a cutout, three values, no texture). They float: statistics only. Live:
`setShaderMaterialParameter("Debug/ParticleRing", "BandHeight", 1.0)`,
`setShaderMaterialParameter("Debug/ParticleRing", "HighColor", "[0.1, 0.8, 0.1, 1]")`.

Comparison of the crates: every picture of one pool (the two launches of a binary, 32 pictures) is paired with its
closest picture in the other binary's pool, in both directions; the same between the two launches of one binary gives
the noise. Mean absolute difference over the three channels, 0 to 255. "Pixels > 4" is, for a picture, the SMALLEST
count of pixels beyond 4 levels over the other pool.

## Results
Every one of the eight launches: exit code 0, 32 pictures, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]` line,
`Insert instance layer "VK_LAYER_KHRONOS_validation"` present, `Log file closed properly`. Every command answered
`ok=True`; `listShaderMaterials()` names the two materials with their values.

The crates, closest picture in the other pool:

| Series | Pairing | Minimum | Median | Maximum | Pixels > 4, worst picture | Pictures without a twin |
|---|---|---|---|---|---|---|
| As loaded | after (32) in before (32) | 0.00036 | 0.02253 | 0.02771 | 57 | 0 |
| | before (32) in after (32) | 0.00036 | 0.02369 | 0.02851 | 47 | 0 |
| | noise: before 1 in before 2 | 0.00117 | 0.02397 | 0.08298 | 84 | 0 |
| | noise: before 2 in before 1 | 0.00117 | 0.02397 | 0.02750 | 31 | 0 |
| | noise: after 1 in after 2 | 0.02131 | 0.07180 | 0.08268 | 108 | 0 |
| | noise: after 2 in after 1 | 0.02131 | 0.07531 | 0.08151 | 104 | 0 |
| Changed live | after (32) in before (32) | 0.00143 | 0.02265 | 0.02663 | 52 | 0 |
| | before (32) in after (32) | 0.00143 | 0.02238 | 0.02706 | 63 | 0 |
| | noise: before 1 in before 2 | 0.01803 | 0.06802 | 0.08251 | 61 | 0 |
| | noise: before 2 in before 1 | 0.01803 | 0.02476 | 0.02633 | 31 | 0 |
| | noise: after 1 in after 2 | 0.01615 | 0.02375 | 0.07945 | 72 | 0 |
| | noise: after 2 in after 1 | 0.01615 | 0.02375 | 0.02753 | 40 | 0 |

Mean of the sixteen pictures of a launch, whole frame: as loaded 80.3040 / 80.3042 (before) and 80.3054 / 80.3031
(after); changed live 79.6113 / 79.6109 and 79.6125 / 79.6125. No two pictures are equal to the bit, in one launch or
across them.

The particles (moving, statistics only):

| Series | Mean of a launch, before | after | Mean pictures of two launches: inside a binary | across the binaries |
|---|---|---|---|---|
| As loaded | 84.5363 / 84.5495 | 84.5312 / 84.5475 | 0.0844 and 0.1045 (201 and 390 pixels beyond 16) | 0.0524 to 0.1084 (7 to 410) |
| Changed live | 84.7213 / 84.7333 | 84.7113 / 84.7372 | 0.1173 and 0.1574 (838 and 1608) | 0.0433 to 0.1547 (24 to 1509) |

## Observations
- No difference between the two binaries above what two launches of one binary show, on the crates as loaded and
  changed live. The two samplers of `FamilyLevel/Rock`, and the block and the sampler `FamilyLevel/Wave` declares for
  the vertex stage as well, are bound as they were: the validation layer reports nothing.
- The live changes are drawn in both binaries: the mean of the crates goes from 80.304 to 79.612 (the left crate turns
  red and glossy, the right one grows), the particles' from 84.54 to 84.73.
- This scene is noisier than the others of the lot (a median of 0.02 to 0.07 between two launches, against 0.0003 for
  `paths`), and never repeats a picture: a pooled series of 32 finds a twin at 0.02 to 0.03, not closer. The proof is
  as sharp as that noise, no sharper. A still dark scene, which repeats eight pictures to the bit (the Moon of the sky
  run), was not built for the file materials.

## References
- Graphics doc `docs/subsystems/graphics/61-the-family-level-of-the-materials.md` (§ Proof), doc
  `46-materials-written-in-a-file.md`.
- Item `docs/todo/material-family-level-carries-the-gpu-plumbing.md`.
- The runs of the lot before this one: `2026-12-28-rtx-3070-ti-material-family-level-path-and-beam.md`,
  `2026-12-28-rtx-3070-ti-material-family-level-sky-atmosphere.md`.
