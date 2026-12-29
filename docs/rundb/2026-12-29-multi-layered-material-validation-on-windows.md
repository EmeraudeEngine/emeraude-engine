---
id: 2026-12-29-multi-layered-material-validation-on-windows
title: The layered material and the terrain's layered ground verified on Windows, on two GPUs
date: 2026-12-29
kind: validation
machines:
  - hardware: "Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB + Intel UHD (Raptor Lake-S)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 621.47, Vulkan 1.4.357; 'Intel(R) RaptorLake-S Mobile Graphics Controller', driver 101.7095, Vulkan 1.4.323"
build: Release
heads:
  projet-alpha: main@dd874d79
  emeraude-engine: develop@1b126fa3
  emeraude-base: develop@cde7bc58
  projet-alpha.data: main@88e5d17d
idle: unknown (not reported)
supersedes: []
tags: [validation, windows, materials, layered-material, array-texture, terrain, clang-tidy, texture-cache]
---

# The layered material and the terrain's layered ground verified on Windows, on two GPUs

## Goal

`Material::LayeredResource` and `Material::SurfaceProgram` (engine `1b126fa3`) were written and proven on Linux.
Do they build under MSVC `/W4 /WX`, pass the gate there, and draw the testbed's terrain with `ground=layers` without
a validation error on an NVIDIA and on an Intel device?

## Setup

The heads above, four trees clean, reconfigured (new engine sources). MSVC 14.44, Ninja, Release and Debug (targets
`all` and the texture bake tool). `GATE_SINCE=HEAD~1 … gate.py commit` (`HEAD~1` is the lot's parent in the engine
and the testbed; in the base, which has no change in the lot, it is its own previous commit, checked again).

Runtime: Release, window-less, own log and cache folders, settings autosave off, the validation layer proven in
every launch (`Insert instance layer "VK_LAYER_KHRONOS_validation"`).

| Launch | |
|---|---|
| 3 | `terrain`, `day-duration=100000,start-phase=25,forest=false,ground=layers`, NVIDIA |
| 3b | the same again, NVIDIA |
| 3c | the same, Intel |
| 4 | `terrain`, default ground, `forest=false`, NVIDIA |
| 4b | `terrain`, `start-phase=20`, forest, default ground, NVIDIA |
| 5 | `light-and-shadow-debug`, `particles=cutout`, NVIDIA |

Pictures: the pose of the Linux run, free fly, 45 s after the load; the NVIDIA ones on the ray-traced lane.

## Results

- **Builds**: Release 0 error, 0 warning; Debug 0 error, 0 warning. `LayeredResource.cpp` and `SurfaceProgram.cpp`
  compiled and linked in both; no C4715, C4702 or C4661.
- **Gate**: exit 1.

  ```
  N/A  include-what-you-use (touched files)
  FAIL clang-tidy (changed lines) (845 s)
  N/A  build (clang)
  OK   build (the MSVC Release build) (89 s)
  OK   touched
  OK   template guard (every header listed)
  OK   no direct stream access
  OK   no direct trigonometric call
  OK   no local hides a name at namespace scope
  OK   cppcheck (touched TUs) (880 s)
  OK   base tests (Release, sharded) (24 s)
  ```

  clang-tidy 21.1.6, 12 TUs: **0 finding on the engine's changed lines**; 2 findings in the testbed's terrain demo
  (`modernize-use-designated-initializers` on the two `Console::ParameterChoice` of its new option), which the
  Linux run of the same version did not report. cppcheck: testbed 1 TU, engine 9, base 2, 0 finding. Base suite:
  3133 passed, 0 failed, 6 skipped. Review list: 343 findings on unchanged lines of 58 including TUs, not triaged.
- **Runtime**: every launch loaded, exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, 0 `[Fatal]` in the two streams
  and the journal, `Log file closed properly`.

  | Launch | `Compressed` lines | New cache files |
  |---|---|---|
  | 3 | 14 | 11 |
  | 3b | 0 | 0 |
  | 3c (Intel) | 133 | 131 |
  | 4 | 0 | 0 |
  | 4b | 0 | 0 |
  | 5 | 0 | 0 |

  Trace lines, identical in 3, 3b and 3c:

  ```
  The layered material 'Grounds/TerrainLayers' holds 5 layer(s) in three array textures of 1024 texels a side.
  Layer 3 ('Rocks/Rocks020') of the layered material 'Grounds/TerrainLayers' does not take from its material: Reflection.
  Layer 4 ('Rocks/Rocks020') of the layered material 'Grounds/TerrainLayers' does not take from its material: Reflection.
  ```
- **Texture report** (`Texture2DArrayResource`, 1024 × 1024, 5 layers, 11 mips):

  | Array | Format | NVIDIA | Intel |
  |---|---|---|---|
  | `Layered/Grounds/TerrainLayers/Albedo` | BC7_SRGB | 6.6797 MiB | 7.75 MiB |
  | `Layered/Grounds/TerrainLayers/Normal` | BC5_UNORM | 6.6797 MiB | 7.75 MiB |
  | `Layered/Grounds/TerrainLayers/Data` | BC7_UNORM | 6.6797 MiB | 7.75 MiB |

  Totals: NVIDIA with the layers 23 textures, 242.91 MiB; NVIDIA with the default ground 23 textures, 226.21 MiB
  (both the figures of the Linux run); Intel with the layers 23 textures, 281.48 MiB.
- **Pictures**, looked at:
  - 3: a pale sand band along the shore, grass on the flats, brown earth on the slopes, grey rock on the cliffs and
    summits; sharp borders and a visible repetition from afar.
  - 3 against 3b, same pose: 0.20 level of mean difference. 3 against the Intel one: 3.53 (another lane, exposure
    not pinned); the same placement of the layers by eye.
  - 4: one brown ground everywhere, the former one by eye (no older picture of that pose). 4b against the binary of
    `0cd0cfc6`: 4.4 to 13.4 levels, for 10.5 to 11.0 within one launch (wind in the trees): it bounds little.
  - 5: the rings red and white, with their holes. Against an older binary: 1.02 to 1.29 levels, for 1.09 to 1.26
    within one launch (they move).
- Captures: 22 added, 22 deleted, each proven by its hash; the folder back to its listing. No instance left.

## Observations

- **Two identical slices are compressed twice on a cold cache**: 14 compressions for 11 new files in launch 3, the 3
  slices of the material written twice in the stack. The same count as on macOS
  (`2026-12-29-apple-m6-layered-material-validation`). Read in the code, not traced slice by slice: the slices of
  an array are encoded in parallel and both copies miss the cache. Harmless for the result (launch 3b compressed
  nothing).
- **The size of an array depends on the device**: 6.6797 MiB on the NVIDIA device (as on Linux), 7.75 MiB on the
  Intel one, 6.7188 MiB on the Apple one, same format, size, layers and levels. Not explained (the allocation's
  alignment is the first suspect).
- **`modernize-use-designated-initializers` is reported by the Windows run only**, for the second time (the same
  check on the previous lot): same clang-tidy version, same configuration file. Not explained.
- The Intel device compressed 133 textures: its cache folder was empty for that device's formats.
- Not covered: a cutout material on the Intel device; the refusals of malformed files; the layered material on a
  mesh; its frame cost on these devices; the Debug binary at run time; AMD.

## References

- Graphics doc `63-layered-materials.md`; item `docs/todo/multi-layer-splat-material.md`.
- The Linux run: `2026-12-29-rtx-3070-ti-layered-material-first-picture`; the earlier Windows run of the array
  textures: `2026-12-29-multi-array-image-validation-on-windows`.
