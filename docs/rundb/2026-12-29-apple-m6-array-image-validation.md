---
id: 2026-12-29-apple-m6-array-image-validation
title: The shared array image and the 2D array texture class checked on macOS
date: 2026-12-29
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics adapters (operating system): 1 | 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 363.5.5)"
build: Release
heads:
  projet-alpha: main@9feb571
  emeraude-engine: develop@0cd0cfc6
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: unknown (not reported)
supersedes: []
tags: [validation, macos, textures, array-texture, animated-texture, texture-cache, layered-material]
---

# The shared array image and the 2D array texture class checked on macOS

## Goal

Lot 3 of the item `multi-layer-splat-material` (engine `0cd0cfc6`: `TextureResource::ArrayImage`,
`AnimatedTexture2D` on it, `TextureResource::Texture2DArray`) was proven on Linux
(`2026-12-29-rtx-3070-ti-array-image-shared-by-two-textures`). Does it build on macOS, do the animated textures still
come from the texture cache without a new compression, and are the pictures the ones of the previous head?

## Setup

A peer session ran the request on the pushed heads; this file is written from its report, by the session which owns
the repository. Trees clean before and after, nothing committed. The validation layer was found loaded in every
launch (`Insert instance layer "VK_LAYER_KHRONOS_validation"`).

- Round 1: the Release, Debug and address-sanitizer application trees reconfigured (new sources), built; the texture
  bake tool built in Release and Debug; `-fsyntax-only -Wdocumentation -Werror` on 18 units (all of
  `Graphics/TextureResource`, `Resources/Manager`, `Renderer.console`, the `.mac.mm` template guard, and the units
  which include `ArrayImage.hpp`, `Texture2DArray.hpp` or `AnimatedTexture2D.hpp` directly).
- Round 2: `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit`.
- Round 3: `water-world` (twice), `terrain`, `liminal`, `light-and-shadow-debug`, on a texture cache first filled by
  the same demos run with the Release binary of `dc04782f` (which also gave the reference pictures); the
  `Compressed WxH texture to` lines counted, `Core.RendererService.getTextureMemory(40)` read, two pictures per launch
  about 3 s apart.

## Results

- Builds: each tree exit 0, 0 error, 0 warning; the bake tool linked in both configurations; the syntax check 18
  units, 0 failed.
- Gate, exit 2:

  ```
     OK   include-what-you-use (touched files) (1 s)
     OK   clang-tidy (changed lines) (121 s)
     ENV  build (clang) (0 s)
     OK   build (GCC Release) (15 s)
     OK   touched (0 s)
     OK   template guard (every header listed) (0 s)
     OK   no direct stream access (4 s)
     OK   no direct trigonometric call (3 s)
     OK   no local hides a name at namespace scope (3 s)
     OK   cppcheck (touched TUs) (16 s)
     OK   base tests (Release, sharded) (7 s)
  ```

  The `ENV` is the missing sanitizer tree of the gate on that machine. clang-tidy: 8 TUs over the three repositories,
  0 finding. cppcheck: engine 5 TUs (the template guard is a `.mm` there, which cppcheck does not read), base 2 TUs,
  0 finding. include-what-you-use judged nothing there ("11 touched shared file(s) not judged here: Linux decides for
  them"). Base suite: 3137 passed, 0 failed, 5 skipped, 3142/3142.
- Launches of `0cd0cfc6`, each: loaded, exit 0, `ID:VUID-` 0, `[Error]` 0 in the streams and the journal,
  `Log file closed properly` present.

  | Launch | `Compressed WxH texture to` lines |
  |---|---|
  | `water-world` | 0 |
  | `water-world`, second | 0 |
  | `terrain` | 0 |
  | `liminal` | 0 |
  | `light-and-shadow-debug` | 0 |

  The 458 files of the texture cache kept their names, sha256 and dates through the five launches.
- `getTextureMemory(40)`, `water-world`: 26 textures, 243.35 MiB;
  `BuiltinOceanNormalMap: class AnimatedTexture2DResource, format BC5_UNORM, 1024x1024, 120 layers, 11 mips, 161.25 MiB`.
  `liminal`: `LiminalWaterNormalsTexture`, `AnimatedTexture2DResource`, `BC5_UNORM`, 512x512, 60 layers, 10 mips,
  20.625 MiB. For each of the four demos the list of textures (every field) equals the one of `dc04782f`: 26, 29, 33
  and 33 entries.
- Pictures, single captures, mean difference out of 255 (px = pixels with a channel off by more than 8):

  | Demo | New against old | Reference spread |
  |---|---|---|
  | `water-world` | 3.36 | two launches of the old binary: 3.80; inside one launch: 5.97 old, 6.12 new |
  | `liminal` | 0.1649, max 7, 0 px | inside one launch: 1.18 old, 1.16 new |
  | `terrain` | 6.65 | inside one launch: 12.36 old, 11.87 new |
  | `light-and-shadow-debug` | 0.0690, 12 px | — |

- Captures: 20 added (10 launches), 20 deleted, each proven by its sha256; the folder back to its 5089 files.

## Observations

- The version 7 texture cache of that machine did not hold all of `water-world` and `liminal` before the run: the
  reference launches of `dc04782f` compressed 3 and 72 textures. `liminal`'s 72 were 70 new files and 2 changed in
  place: an entry of an older version is replaced under its own name.
- The start view of `terrain` does not show the sea: its animated normal map is checked by the texture report only.
- The sunrise sky of `terrain`, burnt to white with yellow clouds, is the same with both binaries: not this lot.
- Not run: a `Texture2DArray` created or sampled on Metal (no demo makes one: its container starts and ends, "Texture
  2D array manager service up !"), the bake tool, the sanitizer binary, a launch without the validation layer, the
  uncompressed path of `ArrayImage`.

## References

- `2026-12-29-rtx-3070-ti-array-image-shared-by-two-textures` (the Linux run of the same lot).
- `docs/subsystems/graphics/62-array-textures.md`; item `docs/todo/multi-layer-splat-material.md`.
