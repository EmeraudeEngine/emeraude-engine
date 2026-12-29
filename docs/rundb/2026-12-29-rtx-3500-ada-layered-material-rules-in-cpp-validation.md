---
id: 2026-12-29-rtx-3500-ada-layered-material-rules-in-cpp-validation
title: The rules of the layered material asked in C++, verified on Windows
date: 2026-12-29
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB + Intel UHD"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@248f354e
  emeraude-engine: develop@b2469f5d
  emeraude-base: develop@cde7bc58
  projet-alpha.data: main@28c3089a
idle: not reported (no frame rate nor duration was measured)
supersedes: []
tags: [validation, windows, materials, layered-material, layer-rules, terrain, console]
---

# The rules of the layered material asked in C++, verified on Windows

## Goal

`Material::LayerRules` (engine `b2469f5d`, graphics doc `63-layered-materials.md` § The rules asked in C++) was
written and proven on Linux, then verified on macOS. Does it build under MSVC, pass the gate, and does its C++ side
give on Windows x86-64 the SAME answers as on Linux: the eight reference points of the console command, the forest
the terrain plants from it?

## Setup

The heads above, the four trees clean before and after. Run by the Windows peer session from a written request;
nothing committed or pushed there, no repository file edited. This file is written from the lines it reported.

- Round 1: MSVC 14.44, Ninja, `/W4 /WX`; the three trees reconfigured (`LayerRules.cpp` in both `build.ninja`),
  Release and Debug built; `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit`.
- Rounds 2 to 5 (Release, window-less, own ports, log, configuration, cache and CEF folders, settings autosave
  off, the validation layer proven inserted in each of the three launches):
  2. `terrain` with `day-duration=100000,start-phase=25,ground=layers`, the forest planted;
  3. on the same instance, `Core.RendererService.getLayeredMaterialLayersAt("Grounds/TerrainLayers", …)` at the
     eight points of the request, then three refusals;
  4. `tools/mcp-conformance.py` on `light-and-shadow-debug`;
  5. `terrain` with `day-duration=100000,start-phase=25` (the default ground), the forest planted.

## Results

Round 1:

- Release: 0 error, 0 warning. Debug: 0 error, 0 warning. `LayerRules.cpp`, `LayeredResource.cpp` and
  `TemplateInstantiation.cpp` compiled in both; no C4307, C4146 or C4459.
- Gate: exit 1.

```
   N/A  include-what-you-use (touched files) (0 s)
   FAIL clang-tidy (changed lines) (788 s)
   N/A  build (clang) (0 s)
   OK   build (GCC Release) (85 s)
   OK   touched (0 s)
   OK   template guard (every header listed) (0 s)
   OK   no direct stream access (5 s)
   OK   no direct trigonometric call (10 s)
   OK   no local hides a name at namespace scope (15 s)
   OK   cppcheck (touched TUs) (853 s)
   OK   base tests (Release, sharded) (24 s)
```

  The build step's label says GCC; it is the MSVC build there. The `FAIL` is the one finding kept on purpose
  (engine ledger), and the only one on the changed lines of 7 units with clang-tidy 21.1.6:
  `..\emeraude-engine\src\Graphics\Renderer.console.cpp:1444: 2 adjacent parameters of 'operator()' of similar type
  ('float') are easily swapped by mistake [bugprone-easily-swappable-parameters]`. No
  `modernize-use-designated-initializers` this time. 346 findings on unchanged lines in the review list, not
  triaged. cppcheck: 1 + 4 + 2 units, 0 finding. In emeraude-base `HEAD~1` is an unrelated commit (`AACuboid.hpp`
  and `test_MathSpace3D.cpp`): 0 finding; suite 3133 passed, 0 failed, 6 skipped.

Rounds 2 to 5, common to the three launches: `Insert instance layer "VK_LAYER_KHRONOS_validation"` present, loaded,
exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, 0 `[Fatal]` in the two streams and the journal,
`Log file closed properly`, 0 "Compressed" (warm cache).

Round 2, `ground=layers` with the forest:

```
The layered material 'Grounds/TerrainLayers' holds 5 layer(s) in three array textures of 1024 texels a side.
=> 678199 trees (budget 750000) in 18173 cells, 19101 entities, 51774 instanced visuals and as many imposters (switch at 150 m)
=> woodland threshold 0.405808 for ~1036800 standable nodes
=> nodes left bare: 1485363 by the open land, 2558967 by the altitude (sea or summits), 558799 by the slope (> 35 deg), 520660 by the ground (another layer than the forest floor shows most), 10837 by a tree already there
=> trees of each species, in the order above: 173188 166953 146390 191668
```

These are the numbers of the Linux run (`2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp`) and of the macOS
one. Pictures looked at: the start view (the player on the ground) and three free-fly poses (low, mid, 910 m). By
eye the trees stand on the grass; the earth patches inside the forest, the rock and the shore sand are bare; the
edge of the forest follows the irregular border of the grass. From 910 m single trees cannot be told apart.

Round 3, each answer as slope; dominant; masks; shares (layers 0 to 4):

| # | Point and normal | Answer |
|---|---|---|
| 1 | (0, 203, 0, 0, 1, 0) | 0.0; 2; 1.0, 0.97766, 0.85005, 0.0, 0.0; 0, 0, 1, 0, 0 |
| 2 | (0, 300, 0, 0, 1, 0) | 0.0; 2; 1, 0, 1, 0, 0; 0, 0, 1, 0, 0 |
| 3 | (120.5, 300, -340.25, 0.3, 1, 0.1) | 17.548; 2; 1, 0, 1, 0, 0; 0, 0, 1, 0, 0 |
| 4 | (-2500, 450, 1800, 0.5, 1, 0) | 26.565; 2; 1, 0, 1, 0, 0; 0, 0, 1, 0, 0 |
| 5 | (1000, 500, 1000, 1, 1, 0) | 45.0; 3; 1, 0, 0, 1, 0; 0, 0, 0, 1, 0 |
| 6 | (64, 700, 64, 0, 1, 0) | 0.0; 4; 1, 0, 0, 0, 0.62254; 0, 0, 0, 0, 1 |
| 7 | (-777.7, 900, 4321.1, 0.2, 1, -0.2) | 15.793; 4; 1, 0, 0, 0, 1; 0, 0, 0, 0, 1 |
| 8 | (3000, 250, -3000, 0, 0, 1) | 90.0; 3; 1, 0, 0, 1, 0; 0, 0, 0, 1, 0 |

The eight answers are those of Linux as printed, about five digits: equality is proven to that precision, not to
the bit. Answer 1 as received:

```
{"dominant":2,"layers":[{"layer":0,"mask":1.0,"material":"Grounds/Mud001","share":0.0},{"layer":1,"mask":0.97766,"material":"Grounds/Sand002","share":0.0},{"layer":2,"mask":0.85005,"material":"Grounds/Grass001","share":1.0},{"layer":3,"mask":0.0,"material":"Rocks/Rocks020","share":0.0},{"layer":4,"mask":0.0,"material":"Rocks/Rocks020","share":0.0}],"material":"Grounds/TerrainLayers","slope":0.0}
```

The three refusals, verbatim:

```
The point is three finite numbers and the normal a finite vector which is not zero.
No loaded layered material is named 'Grounds/Nothing'.
Missing argument 'normalX' (float: The X of the world normal of the surface at the point (any length).)
```

Round 4: `mcp-conformance.py`, exit 0, `2405 checks passed, 0 failed.`

Round 5, the default ground with the forest:

```
=> 682602 trees (budget 750000) in 13046 cells, 13950 entities, 39809 instanced visuals and as many imposters (switch at 150 m)
=> woodland threshold 0.485292 for ~1816464 standable nodes
=> nodes left bare: 2938824 by the open land, 1771536 by the altitude (sea or summits), 329994 by the slope (> 35 deg), 0 by the ground (another layer than the forest floor shows most), 10747 by a tree already there
=> trees of each species, in the order above: 177786 168596 143920 192300
```

Picture: the brown ground and its forest, trees on the earth as before.

Captures: 13 files added (12 pictures, 1 GPU memory report; the two of the conformance tool included), 13 deleted,
each by the sha256 of its copy; the folder back to its previous content. The user's settings and panel layout files
kept their sha256.

## Observations

- With this run the C++ side of the rules gives the same answers on the three OS (Linux x86-64 GCC, Apple arm64
  AppleClang, Windows x86-64 MSVC) at the eight points, to the five digits the command prints, and the forest
  planted from it is the same to the tree on the three.
- Not run: the Intel device of that machine; the Debug binary at run time (no Debug check of the hash or of the
  `StaticVector` bounds); the load time or the frame cost of the forest with the rules; AMD.

## References

- `docs/subsystems/graphics/63-layered-materials.md` (§ The rules asked in C++, § Proof, § Known gaps).
- `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp.md` (the Linux run),
  `docs/rundb/2026-12-29-apple-m6-layered-material-rules-in-cpp-validation.md` (the macOS run).
- `docs/todo/multi-layer-splat-material.md`.
