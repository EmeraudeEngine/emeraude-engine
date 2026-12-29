---
id: 2026-12-29-rtx-3070-ti-surface-program-shared-functions
title: The file materials after the passage from their surface function to the lighting moved to shared functions
date: 2026-12-29
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics adapters (operating system): 2 | 'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10) | 'Raptor Lake-S GT1 [UHD Graphics 770]' (vendor 0x8086, device 0xa780, driver i915)"
build: Release
heads:
  projet-alpha: main@9feb5710
  emeraude-engine: develop@0cd0cfc6 (before) against develop@0cd0cfc6 + the working tree of the lot (after, not committed when measured)
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: false (no build, no gate and no other instance during the runs; one instance at a time)
supersedes: []
tags: [ab, materials, shader-material, surface-program, layered-material]
---

# The file materials after the passage from their surface function to the lighting moved to shared functions

## Goal

The first step of lot 4 of the item `multi-layer-splat-material` takes what surrounds the `surface()` function of a
material out of `Material::ShaderResource` into the free functions of `Material::SurfaceProgram`, for the layered
material to call them too. One question: did the programs and the pictures of the file materials change?

## Setup

- Before: a copy of the Release binaries of the pushed heads (engine `0cd0cfc6`). After: the same heads plus the lot's
  working tree, same build tree.
- Proof data, added for the runs with `--add-data-directory` (not in any repository), five file materials each on a
  mesh of the store crate, beside the demo's own cutout rings (`Debug/ParticleRing`: `UV`, `WorldPosition`,
  `AlphaThreshold`):

  | Material | `Requires` | It also has |
  |---|---|---|
  | `Rock` | `UV`, `TangentSpace` | two textures (one a normal map), a colour and a number |
  | `Wave` | `UV` | a `Displace` file, a texture |
  | `World` | `WorldPosition`, `WorldNormal`, `Time`, `PerceptualQualityFactor` | `s.reactive` written |
  | `Glass` | `UV`, `ViewDirection`, `WorldNormal` | `"BlendingMode": "Normal"`, an emission |
  | `Broken` | `UV` | a `surface()` which does not compile: drawn as an error |

- Every launch: `./projet-alpha --load-demo light-and-shadow-debug --demo-options particles=cutout
  --add-data-directory=<proof data> --window-less --disable-settings-autosave --enable-log=<scratch>
  --config-directory=<scratch> --cache-directory=<scratch, its shader-binaries folder empty>
  --cef-cache-directory=<scratch> --enable-remote-console=7780 --enable-mcp=17779
  --set-vk-layers=VK_LAYER_KHRONOS_validation`, the layer proven loaded, the meshes added with
  `Core.SceneManagerService.addMesh()` side by side at 3 m of the start pose, 15 s waited, exposure pinned at
  f/16, 0.008 s, ISO 100, captures 3 s apart, 1280×720.
- Series A (the five materials, 6 captures): one launch a side. Series B (without `Broken`, 12 captures): one launch a
  side. The shader binaries each launch wrote to its own empty cache are compared by name and sha256; the name of a
  file ends with the hash of the GLSL source it was compiled from.

## Results

| Series | Side | Exit | `VUID-` | `[Error]` lines | Shader binaries written |
|---|---|---|---|---|---|
| A | before | 0 | 0 | 6 | 450 |
| A | after | 0 | 0 | 6 | 450 |
| B | before | 0 | 0 | 0 | 435 |
| B | after | 0 | 0 | 0 | 435 |

- **Shader binaries, before against after**: series A, 450 files, the same names and the same sha256 (`diff` of the
  two sorted lists: empty); series B, 435 files, the same.
- The 6 `[Error]` lines of series A are the same on both sides: the refusal of `Broken`
  (`Unable to compile shader 'MaterialSurface Materials/FamilyLevelBroken' !`, then `The GLSL file 'Source' of the
  shader material 'FamilyLevel/Broken' cannot be used: the material is drawn in magenta until the file is corrected !`).
- **Pictures of series A are not a measurement of the scene**: a shader which fails to compile opens the testbed's
  shader debugger page over the picture; the six captures of each side show that page, identical to the bit.
- **Pictures of series B** (mean over the frame of the largest channel difference, out of 255):

  | Compared | Values |
  |---|---|
  | before against after, capture by capture (12) | 0.530 to 0.838 |
  | successive captures of the launch of before (11) | 1.118 to 1.514 |
  | successive captures of the launch of after (11) | 1.214 to 1.499 |
  | mean of the 12 captures, before against after | mean 0.256, 14 424 pixels beyond 3 |
  | mean of the first 6 against the last 6 captures of before | mean 0.514, 25 065 pixels beyond 3 |

  The pixels beyond 3 lie in x 411-785, y 254-512: the animated rings and the displaced crate.
- Captures: 36 written, 36 deleted by the capture script (each proven by its sha256); the folder is back to its 2272
  names.

## Observations

- The comparison of the binaries is the proof: every program of the scene was generated from the same GLSL text on
  both sides. The pictures only confirm it, inside the noise of an animated scene.
- Not covered: `UV1` and `VertexColor` (no proof geometry carries them under a file material), the lane without
  bindless textures (`writeSurfaceResults()` then declares a black reflection), a blended surface's shadow.
- A test of a broken file material must capture nothing: the picture is the shader debugger page.

## References

- Item `docs/todo/multi-layer-splat-material.md` (lot 4, owner's decision "Fonctions partagées", 2026-12-29).
- `docs/subsystems/graphics/61-the-family-level-of-the-materials.md` § From a surface function to the lighting;
  `docs/subsystems/graphics/46-materials-written-in-a-file.md` § How it works.
- Earlier run on the same class: `2026-12-28-rtx-3070-ti-material-surface-level`.
