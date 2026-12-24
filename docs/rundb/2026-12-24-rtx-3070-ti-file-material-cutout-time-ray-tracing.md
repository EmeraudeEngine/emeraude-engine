---
id: 2026-12-24-rtx-3070-ti-file-material-cutout-time-ray-tracing
title: Materials written in a file, part 3 - the cutout and its shadow, the time, the reactive mask, what the rays see
date: 2026-12-24
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@3c860f77 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@62d4f48
idle: false (no build, no gate and no other instance of this work during the series; other work shares the machine; the exposure is pinned)
supersedes: []
tags: [materials, saphir, cutout, shadows, taa, reactive-mask, ray-tracing]
---

# Materials written in a file, part 3

## Goal

Does a material written in a GLSL file (`Material::ShaderResource`) give, as a cutout, the picture and the shadows of the
`StandardResource` cutout it rewrites? Does a cutout that reads the world space or the time cast the shadow of what is drawn, in the
three kinds of shadow map? What does the `reactive` output change under the temporal anti-aliasing, and which default serves an
author who writes nothing? Do the rays see the file material as the standard one once its `RayTracing` block is written?

## Setup

- One instance a launch, window-less (1280×720), its own configuration and cache folders, a copy of the settings with
  `Core/Graphics/PostProcessing/LightingLane` set (`ScreenSpace` or `RayTracing`), the validation layer on and proven loaded
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"` with `VK_LOADER_DEBUG=layer`):
  `projet-alpha --load-demo light-and-shadow-debug [--demo-options mirror-ground=true] --window-less --disable-settings-autosave
  --enable-log=<scratch>/j.log --config-directory=<scratch>/cfg --cache-directory=<scratch>/cache --cef-cache-directory=<scratch>/cef
  --enable-remote-console=<port> --enable-mcp=<port> --set-vk-layers=VK_LAYER_KHRONOS_validation --add-data-directory=<scratch>/data`.
- The test materials, their GLSL files and their meshes (the crate of the application's data with one material each) live in the
  added data directory. Exposure pinned (`Camera.setExposure(…, 16.0, 0.008, 100.0)`), the menu closed, three crates added by
  `Core.SceneManagerService.addMesh("<mesh>", "<name>", x, 1.2, 3.5, 2.0)` at x = −1.5, 1.5 and 4.5 (one crate at −1.5 for the
  reactive mask), 7 s of wait, then the captures (`Core.RendererService.screenshot()`, one every 2 s).
- "Each light alone": the sun (cascaded map, 4 × 2048), the spot (classic 2D map, 1024) and the bulb (cubemap, 1024) switched by
  `Core.SceneManagerService.<Type>.setEnabled(address, component, 0|1)`, 2.5 s of wait, two captures.
- The scene has three lights and a temporal cycle: a difference is read against the spread of the captures of ONE launch. All the
  figures are means of the absolute difference per channel, out of 255; "> 4" and "> 24" are shares of the pixels.
- Materials (definitions shortened to what matters):
  - `StdCut` / `FileCut`: the palm-leaves texture, `AlphaThreshold` 0.5; `…High`: 0.95, the file one as a variant (`Parent`);
    `FileOpaqueCut`: `{"Parent": "FileOpaque", "AlphaThreshold": 0.5}`.
  - `FileSlabHalf`, `FileSlabAll`: `s.opacity = step(i.worldPosition.y, uTop)` with `Top` 2.2 and 1000, `Requires`
    `WorldPosition`, `WorldNormal`; `FileSlabPlain`: the same without `AlphaThreshold`. `FileWorld`:
    `s.opacity = step(0.5, fract(i.worldPosition.y * 4.0))`.
  - `FileBlink`: `s.opacity = step(0.5, fract(i.time * 0.25))`, `Requires` `Time`.
  - `React…`: `s.albedo = mix(vec3(0.05), vec3(0.9), step(0.5, fract(i.uv.x * 6.0 - i.time * uSpeed)))`, `s.reactive = uReactive`;
    `M` = `Speed` 2, `S` = `Speed` 0; `0`, `49`, `1` = `Reactive` 0, 0.49, 1; `D` = a shader that does not write `s.reactive`.
    Temporal anti-aliasing on in the settings copy (`Core/Graphics/PostProcessing/TemporalAA/Enabled`), but the two `…off` cases.
    Read in the zone of the crate's front face (rows 262 to 418, columns 400 to 540): the band is 28.5 pixels wide, the pattern
    moves by 57 pixels a second.
  - Rays: `StdCut`, `StdRock` (albedo and normal textures), `StdGlow` (emissive metal) against `FileCut`
    (`"RayTracing": {"Albedo": "Leaves", "Roughness": "Roughness"}`), `FileRock`, `FileGlow` with their blocks, and against the same
    three without any block (`NoRT…`). `FileCutOpacity`: `{"Albedo": [0.2, 0.6, 0.2], "Opacity": {"Parameter": "Leaves",
    "SourceChannel": 3}}`.

## Results

Twenty-two launches: exit 0, 0 `VUID-`, the layer loaded, the journal closed properly in each. No `[Error]` line but the 68 of the
launch of the wrong definitions.

**Cutout, lane without ray tracing, eight captures a side**

| Pairs | Closest | Median | Farthest |
|---|---|---|---|
| Standard, one launch | 0.007 (max 16) | 0.020 | 0.026 (max 96, 0.12 % > 4) |
| File, one launch | 0.007 (max 21) | 0.019 | 0.027 (max 100, 0.13 % > 4) |
| Standard / file | 0.005 (max 52) | 0.016 | 0.027 (max 100, 0.13 % > 4) |
| File / the variant that gives a threshold to an opaque parent | 0.006 (max 18) | 0.016 | 0.027 (max 100, 0.13 % > 4) |

**World space in the shadow**: a cutout that lets everything pass (`FileSlabAll` ×3) against the opaque material (`FileSlabPlain` ×3)

| Lights | Mean level | One launch, closest to farthest | Cutout / opaque, closest to farthest |
|---|---|---|---|
| All | 89.34 | 0.008 to 0.010 (max 23) | 0.000 to 0.011 (max 23, 0 % > 24) |
| Sun alone (cascaded map) | 73.60 | 0.007 (max 24) | 0.003 to 0.008 (max 24) |
| Spot alone (classic 2D map) | 44.28 | 0.005 (max 16) | 0.004 to 0.007 (max 16) |
| Bulb alone (cubemap) | 3.79 | 0.001 (max 5) | 0.000 to 0.001 (max 6) |

`FileSlabHalf` and `FileWorld`, each light alone: the shadow on the ground is the one of what is drawn (half a crate, stripes), in the
three kinds of map (captures `spo0`, `dir0`, `poi0` of the launch `world`, looked at).

**Time** (`FileBlink`, `FileScroll`, `FileScrollOpaque`): mean level of the pixels that change, upper part (the crate) and lower part
(its shadow on the ground), eight captures 2 s apart:

| Capture | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| Crate zone | 111.7 | 77.6 | 113.2 | 78.2 | 113.1 | 76.9 | 111.4 | 75.8 |
| Ground zone | 84.9 | 94.5 | 86.0 | 94.3 | 83.8 | 91.5 | 80.8 | 90.4 |

Three captures in a pause (`Core.InputManagerService.keyPress(284, 0)`, 4 s of wait): 0.015 to 0.016 (max 48, 0.01 % > 4).

**Reactive mask** (139 to 140 frames a second)

| Case | Contrast (95th − 5th percentile) | Pixels between the two levels | Median largest step between two rows | Change between two captures |
|---|---|---|---|---|
| Moving, `reactive` 0 | 90.4 | 65.5 % | 22.4 | (the pattern moves) |
| Moving, 0.49 | 144.7 | 9.6 % | 112.7 | |
| Moving, not written (default) | 145.1 | 9.3 % | 115.1 | |
| Moving, 1 | 147.5 | 7.5 % | 150.5 | |
| Still, 0 | 145.9 | 8.4 % | 123.9 | 0.203 |
| Still, 0.49 | 145.0 | 7.7 % | 135.1 | 1.952 |
| Still, not written (default) | 145.5 | 7.7 % | 134.6 | 2.330 |
| Still, 1 | 145.2 | 5.8 % | 151.0 | 5.236 |
| Moving, 0, temporal anti-aliasing off | 145.4 | 1.1 % | 138.2 | |
| Moving, 1, temporal anti-aliasing off | 145.4 | 1.1 % | 138.6 | |

**Rays**, ray-traced lane, mirror ground, three captures a side

| Pairs | Closest | Median | Farthest |
|---|---|---|---|
| Standard, one launch | 0.035 (0.06 % > 4) | 0.036 | 0.037 (max 92, 0.12 % > 4) |
| Standard / file with its `RayTracing` blocks | 0.037 (0.09 % > 4) | 0.044 | 0.048 (max 71, 0.14 % > 4) |
| Standard / file without any block | 4.316 (11.58 % > 4, 4.40 % > 24) | 4.321 | 4.325 (max 179) |

`FileCutOpacity`: clean launch; the reflection in the ground shows the cut leaves in the constant green (capture looked at).

**Wrong definitions**: seventeen, each refused at the load with its own reason, the instance carrying on. Five thresholds: a cutout
that requires `ViewDirection`; a threshold of 1.5, of −0.1, a string; a parameter named `AlphaThreshold`. Twelve `RayTracing` blocks:
an unknown role; a block that is not an object; a number for `Albedo`; an unknown parameter; a parameter that is not a `Float` for
`Roughness`; a `Texture2D` for `Normal`; a `SourceChannel` of 5; a `Factor` on `Albedo`; a `Roughness` of 1.5; an unknown key in a
role; a block in a variant; a `Factor` naming no `Float` parameter.

## Observations

- The file cutout is the standard one to the spread of one launch, in the picture and in the three kinds of shadow map; so is the
  variant that adds a threshold.
- Without the `RayTracing` block the rays see a grey surface and a whole triangle: a twelfth of the pixels are off by more than 4
  levels. The load warns once ("is a cutout the rays see whole").
- `reactive` 0 on a moving pattern loses 38 % of its contrast and leaves two thirds of the pixels between the two levels; 0.49 gives
  the picture of 1 to 3 levels of contrast and keeps the still case 2.7 times calmer than 1. A shader that writes nothing gets the
  figures of 0.49: the default.
- ⚠️ With the temporal anti-aliasing off the mask has no reader: the cases 0 and 1 are the same picture. A first series ran on
  settings where it was off and gave six identical results.
- ⚠️ Before the model-pushed form of the classic 2D depth program, `FileWorld` did not compile there and cast no shadow from the spot
  (`'modelMatrix' : no such field in structure 'pcMatrices'`): [`caution-points.md`](../caution-points.md) § *a depth-only program on
  a classic 2D target has no model matrix*.
- The series ran twice on the same subject: once before the analysers' corrections (the reading of the `RayTracing` block split into
  stages, `ViewUploadContext`), once after, on the final binary. The figures above are the second one; the first one gave the same
  to the spread (cutout standard / file 0.006 to 0.027, rays 0.027 to 0.050 against 4.313).

## Not run

Windows, macOS, AMD. An instanced renderable with a world-space cutout. A live `setParameter()` followed in a traced reflection. The
infinity view and a mesh-shading surface with a world-space cutout (not handled: topic 46, known gaps).

## References

- Item: [`saphir-surface-materials`](../todo/saphir-surface-materials.md), part 3.
- Topic: [`docs/subsystems/graphics/46-materials-written-in-a-file.md`](../subsystems/graphics/46-materials-written-in-a-file.md);
  [`docs/shadow-mapping.md`](../shadow-mapping.md) § *The shadow of a cutout that reads the view or the world space*.
