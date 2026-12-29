---
id: 2026-12-29-apple-m6-layered-material-validation
title: The layered material and the terrain's layered ground verified on macOS
date: 2026-12-29
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@dd874d79
  emeraude-engine: develop@1b126fa3
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@88e5d17
idle: unknown (not reported)
supersedes: []
tags: [validation, macos, materials, layered-material, array-texture, terrain]
---

# The layered material and the terrain's layered ground verified on macOS

## Goal

`Material::LayeredResource` and `Material::SurfaceProgram` (engine `1b126fa3`) were written, built and proven on
Linux only. Do they build without a warning under AppleClang, pass the gate, and draw the testbed's terrain with
`ground=layers` without a validation error on MoltenVK, with the block-compressed arrays?

## Setup

The heads above pulled, trees clean; `.claude-build-release`, `-debug` and `-asan-app` reconfigured (four new engine
sources) and built. Not reconfigured, not used: the TSan tree and a second scratch tree.

Runtime: Release, window-less 1280 × 720, own configuration / cache / CEF folders, console 7780, MCP 17779,
`--disable-settings-autosave`, `--enable-log` in a scratch folder, `--set-vk-layers=VK_LAYER_KHRONOS_validation`.

- a. `--load-demo terrain --demo-options day-duration=100000,start-phase=25,forest=false,ground=layers`
- b. the same, a second launch
- c. the same without `ground=layers`
- d. `--load-demo light-and-shadow-debug --demo-options particles=cutout`

c and d were also run with the binary of `0cd0cfc6` before pulling, as a reference. Pictures: free fly,
`setPosition(0, 910.276, 0)`, `lookAt(-8.19, 908.97, 4.92)`, 45 s after the load.

## Results

- **Builds**: Release, Debug, `asan-app` (AppleClang): exit 0, 0 error, 0 warning each. The texture bake tool built
  in Release and Debug, 0 / 0 (not run).
- **`-fsyntax-only -Wdocumentation -Werror`**: 28 units, 0 failed (all of `Graphics/Material`, `ArrayImage`,
  `Texture2DArray`, `Resources/Manager.cpp`, `Scenes/DefinitionResource.cpp`, the testbed's `Builtin/Terrain.cpp`,
  `TemplateInstantiation.mac.mm`, and the units which directly include a touched header).
- **Gate** (`GATE_SINCE=HEAD~1 … gate.py commit`): exit 2, for the `ENV` line alone (no clang sanitizer tree on that
  machine, as in the earlier runs).

  ```
  OK   include-what-you-use: "19 touched shared file(s) not judged here: Linux decides for them" (it judged nothing)
  OK   clang-tidy: 12 TU(s), 0 finding on the changed lines (review list: 321 on unchanged lines, not read one by one)
  ENV  build (clang)
  OK   build ("GCC Release", AppleClang there): exit 0, 0 error, 0 warning
  OK   touched
  OK   template guard: engine 0 missing, base 0 missing
  OK   direct-io: 85 lines in 17 files, allow-list 17
  OK   portable-math: 332 lines in 93 files, allow-list 93
  OK   hidden-names: 0, 1976 files read
  OK   cppcheck: testbed 1 TU, engine 8 TUs, base 2 TUs, 0 finding (TemplateInstantiation.mac.mm is not read)
  OK   base tests Release: 3137 passed, 0 failed, 5 skipped, 3142/3142 ran
  ```

  emeraude-base has no change in the lot: `HEAD~1` there is its own previous commit, which the gate checked again,
  all OK.
- **Runtime**: each launch exit 0, `Insert instance layer "VK_LAYER_KHRONOS_validation"` present, `ID:VUID-` 0,
  `[Error]` 0 in the streams and the journal, `Log file closed properly`.

  | Launch | `Compressed` lines | New cache files |
  |---|---|---|
  | a | 14 | 11 |
  | b | 0 | 0 |
  | c | 0 | |
  | d | 0 | |

  Trace line in a and b:
  `The layered material 'Grounds/TerrainLayers' holds 5 layer(s) in three array textures of 1024 texels a side.`
  Also: layers 3 and 4 (`Rocks/Rocks020`) `does not take from its material: Reflection.`
- **Texture report** (a and b): the block-compressed formats, not the fallback.

  ```
  Layered/Grounds/TerrainLayers/Albedo  BC7_SRGB   1024x1024, 5 layers, 11 mips, 6.7188 MiB
  Layered/Grounds/TerrainLayers/Normal  BC5_UNORM  1024x1024, 5 layers, 11 mips, 6.7188 MiB
  Layered/Grounds/TerrainLayers/Data    BC7_UNORM  1024x1024, 5 layers, 11 mips, 6.7188 MiB
  ```

  Texture total: 244.84 MiB with `ground=layers`, 228.01 MiB with the default ground.
- **Pictures**, looked at:
  - a: a thin pale sand band along the shore and around the ponds, green grass on the flats, brown earth on the
    slopes, grey rock on the cliffs and summits; contours on smooth level lines, the tiling visible at a distance.
  - c: the former picture. Mean absolute difference with the `0cd0cfc6` binary 0.28 / 255, 0.02 % of the pixels
    above 16; two pictures 3 s apart in one run differ by 2.84.
  - d: the rings drawn with their holes. Difference with the previous binary 0.25 / 255; 1.22 between two pictures
    of one run.
- Captures: 14 added by the 7 launches, 14 deleted, each proven by its hash; the folder back to its listing.

## Observations

- **Two identical slices are compressed twice on a cold cache.** 14 compressions for 11 new files: 3 too many, the
  3 slices of the material written twice in that stack. Read in the code, not proven: `ArrayImage.cpp` encodes the
  slices of an array in parallel, so two identical ones can both miss the cache at the same time. The cache is
  correct afterwards (launch b compressed nothing); the cost is extra work at the first load. The Linux run of the
  first picture could not show it: its cache had been filled by another material first.
- **An array is 6.7188 MiB there against 6.6797 MiB on the Linux device**, same format, size, layers and levels. Not
  explained.
- **`getTextureMemory()` lists no owner for the three arrays**: its material part walks the standard materials
  only. They are in its textures and in its total. The same holds for a material written in GLSL, by the code.
- Not run there: the refusals of malformed files; a layered material on a mesh or in a scene definition; a scene
  with the forest; other poses; any frame rate or GPU time; a launch without the validation layer; the sanitizer
  binary; the bake tool; the TSan tree.

## References

- Graphics doc `63-layered-materials.md`; item `docs/todo/multi-layer-splat-material.md`.
- The Linux run: `2026-12-29-rtx-3070-ti-layered-material-first-picture`.
