---
id: 2026-12-29-multi-array-image-validation-on-windows
title: The shared array image and the 2D array texture class checked on Windows, on two GPUs
date: 2026-12-29
kind: validation
machines:
  - hardware: "Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB + Intel UHD (Raptor Lake-S)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 621.47, Vulkan 1.4.357; 'Intel(R) RaptorLake-S Mobile Graphics Controller', driver 101.7095, Vulkan 1.4.323"
build: Release
heads:
  projet-alpha: main@9feb5710
  emeraude-engine: develop@0cd0cfc6
  emeraude-base: develop@cde7bc58
  projet-alpha.data: main@f10eeb63
idle: unknown (not reported)
supersedes: []
tags: [validation, windows, textures, array-texture, animated-texture, texture-cache, clang-tidy, layered-material]
---

# The shared array image and the 2D array texture class checked on Windows, on two GPUs

## Goal

Lot 3 of the item `multi-layer-splat-material` (engine `0cd0cfc6`) was proven on Linux
(`2026-12-29-rtx-3070-ti-array-image-shared-by-two-textures`) and checked on macOS
(`2026-12-29-apple-m6-array-image-validation`). Does it build with MSVC, does the gate pass there, and do the animated
textures still come from the texture cache without a new compression?

## Setup

A peer session ran the request on the pushed heads; this file is written from its report, by the session which owns
the repository. The four trees clean, nothing committed, no repository file edited. The validation layer was proven
in every launch (`Insert instance layer "VK_LAYER_KHRONOS_validation"`, the layer shipped with the build).

- Round 1: MSVC 14.44, Ninja, `/W4 /WX`, trees reconfigured, targets `all` and `EmeraudeTextureBake`, Release and
  Debug.
- Round 2: `GATE_SINCE=HEAD~1 gate.py commit` (`HEAD~1` is `dc04782f` in the engine).
- Round 3: six launches, Release, window-less, own log and cache folders, settings autosave off, the texture caches
  of the `dc04782f` runs kept.

## Results

- Builds: Release 0 error, 0 warning; Debug 0 error, 0 warning. `ArrayImage.cpp` and `Texture2DArray.cpp` compiled
  and linked in both. No C4459, C4305 or C4661.
- Gate, exit 1:

  ```
     N/A  include-what-you-use (touched files) (0 s)
     FAIL clang-tidy (changed lines) (875 s)
     N/A  build (clang) (0 s)
     OK   build (GCC Release) (98 s)      [the step's label; it is MSVC there]
     OK   touched (0 s)
     OK   template guard (every header listed) (0 s)
     OK   no direct stream access (6 s)
     OK   no direct trigonometric call (13 s)
     OK   no local hides a name at namespace scope (9 s)
     OK   cppcheck (touched TUs) (687 s)
     OK   base tests (Release, sharded) (26 s)
  ```

  clang-tidy 21.1.6, 8 TUs, 2 findings:

  ```
  ..\emeraude-engine\src\Graphics\TextureResource\ArrayImage.cpp:231: use designated initializer list to initialize 'MipLevelData' [modernize-use-designated-initializers]
  ..\emeraude-engine\src\Graphics\TextureResource\ArrayImage.cpp:345: use designated initializer list to initialize 'MipLevelData' [modernize-use-designated-initializers]
  ```

  Both lines moved as they were from `AnimatedTexture2D.cpp`: the code is not new, its place is. The fix the peer
  tried on a scratch copy (the four members named, `depth` left to its default of 1) removes both findings and
  compiles with the Release flags; it was not run at run time there. cppcheck: engine 6 TUs, 0; base 2 TUs, 0. Base
  suite: 3133 passed, 0 failed, 6 skipped. Review list: 328 findings on unchanged lines of 54 including TUs, not
  triaged.
- Six launches. Every one: loaded, exit 0, 0 `VUID-`, 0 `UNASSIGNED`, 0 `[Error]`, 0 `[Fatal]` in both streams and
  the journal, `Log file closed properly`.

  | Launch | `Compressed` lines | Cache files | Old files whose bytes changed |
  |---|---|---|---|
  | `water-world` 1, RTX | 3 | 385 → 388 | 0 |
  | `water-world` 2, RTX | 0 | 388 → 388 | 0 |
  | `terrain`, sun frozen, RTX | 0 | 388 → 388 | 0 |
  | `liminal`, RTX | 72 | 388 → 458 | 2 (version 6 redone) |
  | `terrain`, above the sea, RTX | 0 | 458 → 458 | 0 |
  | `light-and-shadow-debug`, Intel | 0 | 257 → 257 | 0 |

  The 3 of the first `water-world` are 2048² textures new to that cache (1 BC5, 2 BC7). None of the 120 ocean frames
  (1024²) was compressed again: the entries written by the `dc04782f` binary are found by this one. `liminal` had
  never run on that cache. `water-world` ran on the ray-traced lane ("Lanes resident: ScreenSpace + RayTracing. Lane
  selected: RayTracing.").
- `getTextureMemory(40)`, identical in both `water-world` launches and in `terrain`:
  `BuiltinOceanNormalMap | AnimatedTexture2DResource | BC5_UNORM | 1024x1024 | 120 layers | 11 mips | 160.31 MiB`;
  `liminal`: `LiminalWaterNormalsTexture | AnimatedTexture2DResource | BC5_UNORM | 512x512 | 60 layers | 10 mips |
  20.156 MiB`. Classes present: `water-world` 17 `Texture2DResource`, 7 `AnimatedTexture2DResource`, 2
  `TextureCubemapResource` (26 textures, 241.55 MiB); `terrain` 20, 7, 2 (29 textures, 229.22 MiB); `liminal` 23, 7, 2
  and 1 `AnimatedTextureCubemapResource` (33 textures, 175.41 MiB).
- Pictures, looked at by the peer: `water-world` islands, foam and waves, the waves differ between captures;
  `liminal` the water moves between captures 3 and 9 s apart (mean change 2.4 to 2.6 levels on the water, 0.3 on the
  pillar); `terrain` from (0, 760, 0) in four directions: the sea is drawn with its ripples; `light-and-shadow-debug`
  on Intel as before by eye.
- 24 captures added and deleted, each proven by its hash; no instance left running.

## Observations

- The clang-tidy check `modernize-use-designated-initializers` reported on Windows what the same version did not
  report on Linux nor on macOS, for the second time (the ledger's row of 2026-12-24). Not explained. The two lines
  are fixed in the next lot of the engine.
- The animation of the sea in `terrain` is not proven by that run (the player falls between two captures). From
  760 m the ripples show a regular repeated pattern on the far water; no older picture of that pose exists to say
  whether it is new.
- Not covered: `Texture2DArray` is only compiled there (no demo creates one, nothing samples it, its refusals were
  not provoked); no byte comparison of the cache files with Linux; no picture of `water-world` or `liminal` from an
  older head; block compression off; the Debug binary at run time; the bake tool built, not run; AMD.

## References

- Item `docs/todo/multi-layer-splat-material.md`; graphics doc `62-array-textures.md`.
- Earlier runs: `2026-12-29-rtx-3070-ti-array-image-shared-by-two-textures`,
  `2026-12-29-apple-m6-array-image-validation`.
