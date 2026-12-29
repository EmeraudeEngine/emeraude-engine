---
id: 2026-12-29-rtx-3070-ti-array-image-shared-by-two-textures
title: The animated textures after their image moved to a shared function, and the first 2D array textures
date: 2026-12-29
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics adapters (operating system): 2 | 'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10) | 'Raptor Lake-S GT1 [UHD Graphics 770]' (vendor 0x8086, device 0xa780, driver i915)"
build: Release
heads:
  projet-alpha: main@9feb5710
  emeraude-engine: develop@dc04782f (before) against develop@dc04782f + the working tree of the lot (after, not committed when measured)
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: false (no build, no gate and no other instance during the runs; one instance at a time)
supersedes: []
tags: [ab, textures, array-texture, animated-texture, texture-cache, layered-material]
---

# The animated textures after their image moved to a shared function, and the first 2D array textures

## Goal

Lot 3 of the item `multi-layer-splat-material` takes what makes the image of a 2D array out of
`TextureResource::AnimatedTexture2D` into `TextureResource::ArrayImage`, and adds `TextureResource::Texture2DArray` on
the same functions. Two questions: did the animated textures change (files written to the texture cache, order of the
frames, pictures, compressed and uncompressed), and does a `Texture2DArray` get created, listed and refused as written?

## Setup

- Before: a Release build of the pushed heads in detached worktrees (engine `dc04782f`). After: the same heads plus
  the lot's working tree.
- Proof data, added for the runs with `--add-data-directory` (not in any repository): three 256² RGBA images of
  distinct hues with a checker of a different period each, three grey-scale ones; two movies of three frames held
  20 000 ms each (`Colours`, `Greys`); a standard material with `Albedo` = animated texture `Colours`, `Roughness` =
  animated texture `Greys`, `Metalness` 0; a mesh of the store crate with that material.
- Every launch: `./projet-alpha --load-demo light-and-shadow-debug --add-data-directory=<proof data>
  --disable-settings-autosave --enable-log=<scratch> --config-directory=<scratch> --cache-directory=<scratch>
  --cef-cache-directory=<scratch> --enable-remote-console=7780 --enable-mcp=17779
  --set-vk-layers=VK_LAYER_KHRONOS_validation --window-less`, then exposure pinned 16 / 0.008 / 100 and
  `Core.SceneManagerService.addMesh("ArrayProof/CrateGreys", "ProofCrate", 0.0, 1.6, 3.0, 3.0)`.
- Series A (pictures): four launches, before and after, block compression on (the default) and off (a settings copy
  with `Core/Graphics/Texture/BlockCompression` false); the texture cache shared with the user's; 20 captures 4 s
  apart from 12 s after the crate; the crate's face read on 255 × 255 pixels (rows 110-364, columns 515-769 of the
  1280 × 720 picture); `Core.RendererService.getTextureMemory()` read at the end.
- Series B (cache files): two launches, before and after, each on its OWN EMPTY texture cache folder; the files
  compared by name and sha256.
- Series C (`Texture2DArray`): a temporary probe at the head of the demo's `onBuilding()` (removed afterwards, in no
  commit) creating, through `Container::getOrCreateResourceSync()`: `Probe/ColourSRGB` (3 slices 256² RGBA,
  `enableSRGB`), `Probe/DataAlpha` (4 slices 512² RGBA with alpha 0, `enableDataAlpha`), `Probe/Normals` (2 slices 256²,
  `enableNormalMap`), `Probe/Grey` (2 slices 128², one channel), then three faulty ones: `Probe/TwoSizes` (256² twice
  then 128²), `Probe/NoSlice`, `Probe/ThreeChannels` (RGB); `Core.RendererService.getTextureMemory(4000)` read.

## Results

Every launch below: validation layer proven inserted, exit 0, journal closed properly.

**Series A**: 0 `VUID-`, 0 `[Error]` on the four launches.

| | before, compressed | after, compressed | before, uncompressed | after, uncompressed |
|---|---|---|---|---|
| Order of the frames on the 20 captures (dominant channel of the face) | RRGGGGBBBBBRRRRRGGGG | the same | the same | the same |
| Mean colour of the face, first capture | 189.5 / 32.0 / 22.0 | 189.5 / 32.0 / 22.0 | 189.5 / 32.0 / 22.0 | 189.5 / 32.0 / 22.0 |
| The material's textures in the report | 2 distinct, 0.39844 MiB | 2 distinct, 0.39844 MiB | 2 distinct, 1.2891 MiB | 2 distinct, 1.2891 MiB |

Mean absolute difference of the face (largest channel, levels out of 255), capture by capture:

- before against after, compressed: 0.14 0.14 0.09 0.19 0.05 0.09 0.18 0.04 0.07 0.06 0.05 0.08 0.35 0.08 0.07
  **14.08** 0.09 0.08 0.06 0.08
- before against after, uncompressed: 0.13 0.13 0.08 0.09 0.10 0.10 **2.44** 0.06 0.08 0.08 0.06 0.14 0.17 0.10 0.14
  **8.45** 0.09 0.11 0.10 0.11
- inside one launch (before, compressed), each capture against the next: 0.11 151.27 1.60 0.79 0.10 80.01 56.38 3.00
  0.11 0.09 148.87 1.79 2.06 0.04 43.25 133.10 2.30 0.10 0.09

Captures 6 and 15 fall ON a change of frame (the mean colour of capture 6 is 48 / 101 / 107, between the green and
the blue frames): the temporal anti-aliasing mixes two frames there and the instant differs from one launch to the
next.

**Series B**: 0 `VUID-`, 0 `[Error]`. 241 files in each cache (43 MiB), the same 241 names, the same 241 sha256 (`diff`
of the two sorted listings: empty). The six last written in both are the proof movies' slices: three of 87 532 bytes
(BC7, 256² with its levels) and three of 43 828 bytes (BC4), under the same names.

**Series C**: first launch, with the probe holding its textures in a static: the probe's lines as below, then at the
exit VMA's "Some allocations were not freed before destruction of this memory block!", 4 `VUID-` (first:
`VUID-vkDestroyDevice-device-05137`), "The Vulkan selected graphics device '' smart pointer still have 12 uses !" and
exit code -11. Second launch, the static removed: 0 `VUID-`, exit 0, 18 `[Error]` lines, all of the three refusals:

```
PROBE-ARRAY ColourSRGB: created slices 3 256x256 bytes 787112
PROBE-ARRAY DataAlpha: created slices 4 512x512 bytes 4194984
PROBE-ARRAY Normals: created slices 2 256x256 bytes 524968
PROBE-ARRAY Grey: created slices 2 128x128 bytes 33448
Unable to load the array texture 'Probe/TwoSizes': the slice 2 is 128x128 with 4 channel(s) but the slice 0 is 256x256 with 4 !
PROBE-ARRAY TwoSizes: created slices 1 4x4 bytes 744
Unable to load the array texture 'Probe/NoSlice': no slice provided !
PROBE-ARRAY NoSlice: created slices 1 4x4 bytes 744
Unable to load the array texture 'Probe/ThreeChannels': the slice 0 has 3 channel(s), an array texture takes 4 (RGBA) or 1 (grey-scale) !
PROBE-ARRAY ThreeChannels: created slices 1 4x4 bytes 744
PROBE-ARRAY Default: created slices 1 4x4 bytes 744
```

The texture report:

| Name | Class | Format | Size | Layers | Levels | MiB |
|---|---|---|---|---|---|---|
| `Probe/DataAlpha` | `Texture2DArrayResource` | BC7_UNORM | 512² | 4 | 10 | 1.3438 |
| `Probe/ColourSRGB` | `Texture2DArrayResource` | BC7_SRGB | 256² | 3 | 9 | 0.25781 |
| `Probe/Normals` | `Texture2DArrayResource` | BC5_UNORM | 256² | 2 | 9 | 0.17188 |
| `Probe/Grey` | `Texture2DArrayResource` | BC4_UNORM | 128² | 2 | 8 | 0.027344 |
| `Default` | `Texture2DArrayResource` | BC4_UNORM | 4² | 1 | 3 | 0.0014648 |

Captures: 88 added by the launches, 88 deleted (each by the sha256 of its copy), the folder back to its listing of
before (2272 names).

## Observations

- The move changed nothing which was measured: same cache entries to the byte, same order, pictures within 0.35 level
  on the captures of a held frame.
- A capture taken on a change of frame of an animated texture is not comparable between two launches (up to 14
  levels), and the two captures after it still move by 1.6 to 3 levels inside ONE launch: only settled captures of a
  held frame compare.
- The crash of the first probe launch was the probe's own (a static `shared_ptr` to textures outliving the renderer),
  not the class: without it the exit is clean.
- Not proven here: a shader SAMPLING a `Texture2DArray` (no reader exists yet), the stop of a load in the middle of
  the slices, the fallback of one slice failing to compress, any other operating system.

## References

- Item `docs/todo/multi-layer-splat-material.md` (lot 3); graphics doc `62-array-textures.md`.
- Earlier run of the same path: `2026-12-28-rtx-3070-ti-data-alpha-of-a-packed-texture`.
