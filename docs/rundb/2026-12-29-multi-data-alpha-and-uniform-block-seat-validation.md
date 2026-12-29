---
id: 2026-12-29-multi-data-alpha-and-uniform-block-seat-validation
title: The alpha stated by the usage and the refusal of a block with no seat verified on macOS and Windows
date: 2026-12-29
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory"
    os: "macOS 27.2.1"
    driver: "Graphics adapters (operating system): 1 | 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 363.5.5); MoltenVK"
  - hardware: "Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB + Intel RaptorLake-S Mobile Graphics"
    os: "Windows 11, MSVC 14.44"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 621.47, Vulkan 1.4.357 / 'Intel(R) RaptorLake-S Mobile Graphics Controller', driver 101.7095, Vulkan 1.4.323"
build: Release (and Debug builds; functional runs)
heads:
  projet-alpha: main@9feb5710
  emeraude-engine: develop@dc04782f
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: false (functional checks; exposure not pinned)
supersedes: []
tags: [validation, textures, alpha, texture-cache, uniform-buffer, macos, windows, intel]
---

# The alpha stated by the usage and the refusal of a block with no seat verified on macOS and Windows

## Goal

Engine `dc04782f` states the meaning of a texture's alpha by its usage (texture cache version 7) and refuses a uniform
block with no seat in a bank; both were proven on Linux (`2026-12-28-rtx-3070-ti-data-alpha-of-a-packed-texture`). Do
Apple clang and MSVC compile them without a warning, does version 7 rewrite the caches, and do the scenes draw as
before on the two other systems?

## Setup

On each system: the four heads pulled, Release and Debug builds of `all` and `EmeraudeTextureBake`,
`GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit`, then window-less launches of `light-and-shadow-debug`, `relief`
and `terrain` with the validation layer, settings autosave off, folders of their own; on Windows also on the Intel
device. "Do not commit or push."

## Results

### macOS (Apple M6)

- Builds: Release, Debug and the sanitizer application tree, 0 error, 0 warning; `EmeraudeTextureBake` linked (not
  run). `clang -fsyntax-only -Wdocumentation -Werror`: 48 units, 0 failed.
- Gate, exit 2: clang-tidy FAIL with exactly 1 finding on the changed lines (12 units), the one kept on purpose
  (`TextureCompressor::compress()` "can be made static"); `build (clang)` ENV (that tree does not exist there);
  include-what-you-use judged nothing ("18 touched shared file(s) not judged here: Linux decides for them"); cppcheck
  engine 10 units and base 2 units, 0 finding; base suite 3137 passed, 0 failed, 5 skipped, 3142 / 3142 ran. The review
  list holds 373 findings on unchanged lines of 59 units (not read).
- 7 launches, each: layer proven inserted, 0 `VUID-`, 0 `[Error]`, exit 0, journal closed. `light-and-shadow-debug`
  ready in 12 s then 11 s, its second picture against the one of engine `4a29cf5e`: mean 0.0023, 15 pixels;
  `relief` 10 s / 10 s, mean 0.2456, max 6, 0 pixel above the threshold; `terrain` 31 s / 27 s, a moving scene, the
  same look; one more `terrain` with `day-duration=100000,start-phase=25`: mean colour 135.56 / 126.31 / 94.01 against
  135.53 / 126.22 / 93.94.
- Version 7 costs 2 to 4 s on the first launches. The cache folder then holds 363 files at version 7 and 22 at
  version 6 (not investigated).
- Captures: 7 added, 7 deleted, the folder identical (5089 files).

### Windows (RTX 3500 Ada, Intel)

- Builds (MSVC 14.44, Ninja, `/W4 /WX`): Release and Debug, 0 error, 0 warning; the engine library and
  `EmeraudeTextureBake` relinked in both.
- Gate, exit 1: include-what-you-use N/A, `build (clang)` N/A, the MSVC Release build OK, touched, template guard,
  direct stream access, trigonometric calls and hidden names OK, cppcheck OK (engine 10 units, base 2 units, 0), base
  suite OK (3133 passed, 0 failed, 6 skipped); clang-tidy 21.1.6 FAIL on 12 units with 1 finding on the changed lines,
  verbatim: `..\emeraude-engine\src\Graphics\TextureCompressor.cpp:225: method 'compress' can be made static
  [readability-convert-member-functions-to-static]`. The review list holds 401 findings on unchanged lines of 58
  units, not triaged; one line of it was pointed out: `Renderer.cpp:1451`, "Potential leak of memory pointed to by
  field '_Rep'" [clang-analyzer-cplusplus.NewDeleteLeaks], on the `retireAction()` which captures the previous
  GrabPass (a file this commit does not touch; not investigated).
- 11 launches, each: layer proven inserted (`Insert instance layer "VK_LAYER_KHRONOS_validation"`), loaded, exit 0,
  0 `VUID-`, 0 `UNASSIGNED`, 0 `[Error]`, 0 `[Fatal]` in both streams and the journal, "Log file closed properly".
  Count of "Compressed WxH texture to BCn" lines in the journal, first run then second run on the cache the first
  filled:

  | Launch | First run | Second run |
  |---|---|---|
  | `light-and-shadow-debug`, RTX | 238 | 0 |
  | `relief`, RTX | 2 | 0 |
  | `terrain`, RTX | 126 | 0 |
  | `light-and-shadow-debug`, Intel | 238 | 0 |
  | `terrain`, sun frozen, EMPTY cache | 345 | 0, and 0 in a third run |

  (`relief` and `terrain` found part of their chains already redone by the launches before them.)
- Version 7: the old files were compressed again and rewritten under the same names (385 files before and after on
  the RTX cache, 257 on the Intel one). Read from the headers afterwards: 363 files at version 7 and 22 at version 6
  on the RTX cache, 235 and 22 on the Intel one; those 22 were not rewritten by these launches (taken for textures of
  demos not run).
- Pictures (mean absolute difference, levels out of 255, exposure not pinned): `light-and-shadow-debug`, just
  compressed against read from the cache: RTX 0.016 to 0.127, Intel 0.046 to 0.136; against the pictures of engine
  `fffd2f70`: RTX 0.118 to 0.156, Intel 0.045 to 0.119. `relief`, just compressed against read from the cache: 0.568
  to 0.753; against older heads 0.618 to 0.780; inside one launch 0.73 to 0.76. `terrain` with
  `start-phase=20,day-duration=100000`: just compressed against read from the cache, median 9.5 and 9.6; inside one
  launch, median 9.2 to 11.0: only a gross fault is excluded; by eye the same picture (ground, bark and leaves
  textured, no halo seen around the leaves).
- Captures: 33 added, 33 deleted (each proven by sha256), the folder back to its 4432 names.

## Observations

- No defect found on either system; the only gate failure is the finding the ledger keeps on purpose.
- Both systems keep 22 cache files at version 6 beside the version 7 ones: files of textures no launch asked again,
  not a refusal to rewrite (a file is rewritten when its texture is loaded). A cache never shrinks by itself.
- macOS reported `terrain` with its default options showing a sky burnt to white with yellow clouds at the capture
  (not attributed to this commit, not investigated).
- Not covered on either system: the bake tool run (`--data-alpha`), a packed data texture whose alpha has holes (the
  path this commit fixes: its proof is the Linux run), the refusal of an oversized uniform block provoked, the Debug
  binary at run time, ThreadSanitizer, AMD.

## References

- Commit: engine `dc04782f`. Linux runs: `2026-12-28-rtx-3070-ti-data-alpha-of-a-packed-texture`.
- Graphics docs `39-material-texture-packing.md` § *What the alpha of a texture means*, `05-5-material-ubo-system.md`
  § *A block must fit a frame's region of a bank*.
