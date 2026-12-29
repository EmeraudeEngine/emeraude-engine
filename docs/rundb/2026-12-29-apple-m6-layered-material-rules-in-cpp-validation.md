---
id: 2026-12-29-apple-m6-layered-material-rules-in-cpp-validation
title: The rules of the layered material asked in C++, verified on macOS
date: 2026-12-29
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@248f354e761b
  emeraude-engine: develop@b2469f5d30fc
  emeraude-base: develop@cde7bc58b5e2
  projet-alpha.data: main@28c3089ab74e
idle: not reported (no frame rate nor duration was measured)
supersedes: []
tags: [validation, macos, materials, layered-material, layer-rules, terrain, console]
---

# The rules of the layered material asked in C++, verified on macOS

## Goal

`Material::LayerRules` (engine `b2469f5d`, graphics doc `63-layered-materials.md` § The rules asked in C++) was
written and proven on Linux. Does it build under AppleClang, pass the gate, and does its C++ side give on Apple
arm64 the SAME answers as on Linux x86-64: the eight reference points of the console command, the forest the
terrain plants from it?

## Setup

The heads above, trees clean. Run by the macOS peer session from a written request; nothing committed or pushed
there. This file is written from the lines it reported.

- Round 1: the Release, Debug and ASan application trees reconfigured and built; `-fsyntax-only -Wdocumentation
  -Werror` on the touched units; `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit`.
- Rounds 2 to 5 (Release, window-less, own configuration, cache and CEF folders, ports 7780 / 17779, settings
  autosave off, the validation layer proven inserted in each of the four launches):
  2. `terrain` with `day-duration=100000,start-phase=25,ground=layers`, the forest planted;
  3. on the same instance, `Core.RendererService.getLayeredMaterialLayersAt("Grounds/TerrainLayers", …)` at the
     eight points of the request, then three refusals;
  4. `tools/mcp-conformance.py` on `light-and-shadow-debug`;
  5. `terrain` with `day-duration=100000,start-phase=25` (the default ground), the forest planted.

## Results

Round 1:

- Release, Debug, ASan application: exit 0, 0 error, 0 warning each.
- `-fsyntax-only -Wdocumentation -Werror`: 29 units, 0 failed.
- Gate: exit 2.

```
   OK   include-what-you-use (touched files) (1 s)
   FAIL clang-tidy (changed lines) (48 s)
   ENV  build (clang) (0 s)
   OK   build (GCC Release) (14 s)
   OK   touched (0 s)
   OK   template guard (every header listed) (0 s)
   OK   no direct stream access (4 s)
   OK   no direct trigonometric call (4 s)
   OK   no local hides a name at namespace scope (3 s)
   OK   cppcheck (touched TUs) (43 s)
   OK   base tests (Release, sharded) (7 s)
```

  The `FAIL` is the one finding kept on purpose (engine ledger), and the only one on the changed lines of 7 units:
  `../emeraude-engine/src/Graphics/Renderer.console.cpp:1444: 2 adjacent parameters of 'operator()' of similar type
  ('float') are easily swapped by mistake [bugprone-easily-swappable-parameters]`. 324 findings on unchanged lines
  in the review list, not read one by one. The `ENV` of the clang build is the known absence of that tree on this
  machine. include-what-you-use judged nothing ("10 touched shared file(s) not judged here: Linux decides for
  them"). cppcheck: 1 + 3 + 2 units, 0 finding. In emeraude-base `HEAD~1` is an unrelated commit (4 files):
  clang-tidy and cppcheck clean, suite 3137 passed, 0 failed, 5 skipped, 3142 / 3142.

Rounds 2 to 5, common to the four launches: `Insert instance layer "VK_LAYER_KHRONOS_validation"` present, exit 0,
0 `ID:VUID-`, 0 `[Error]` in the streams and the journal, `Log file closed properly`.

Round 2, `ground=layers` with the forest:

```
The layered material 'Grounds/TerrainLayers' holds 5 layer(s) in three array textures of 1024 texels a side.
=> 678199 trees (budget 750000) in 18173 cells, 19101 entities, 51774 instanced visuals and as many imposters (switch at 150 m)
=> trees of each species, in the order above: 173188 166953 146390 191668
=> species mix: 2.69928 species per cell, the dominant group holds 68.1123 % of its trees
=> old growth: 18771 trees (grove threshold 0.665652), the nearest grove at (595.25, 598.102, -592.25)
=> woodland threshold 0.405808 for ~1036800 standable nodes
=> nodes left bare: 1485363 by the open land, 2558967 by the altitude (sea or summits), 558799 by the slope (> 35 deg), 520660 by the ground (another layer than the forest floor shows most), 10837 by a tree already there
```

The trees, the cells, the threshold and the nodes left bare by the ground are the numbers of the Linux run
(`2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp`). Three pictures looked at (90 m above the nearest grove,
510 m, 910 m): the trees stand on the grass, down to small isolated patches of it; the earth patches, the sand of
the shores and the rock are bare. In an enlarged crop one trunk stands exactly on the border between grass and
earth; none was seen clearly outside the grass.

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

The eight answers are those of Linux, digit for digit as printed. Answer 1 as received:

```
{"dominant":2,"layers":[{"layer":0,"mask":1.0,"material":"Grounds/Mud001","share":0.0},{"layer":1,"mask":0.97766,"material":"Grounds/Sand002","share":0.0},{"layer":2,"mask":0.85005,"material":"Grounds/Grass001","share":1.0},{"layer":3,"mask":0.0,"material":"Rocks/Rocks020","share":0.0},{"layer":4,"mask":0.0,"material":"Rocks/Rocks020","share":0.0}],"material":"Grounds/TerrainLayers","slope":0.0}
```

The three refusals, each with `ok=false`:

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
```

Before pulling, the same launch was run with the previous binary (engine `83b13e6c`, projet-alpha `0a1e5998`): the
same trees, cells, entities, species counts, grove and woodland threshold.

Added by the peer: `ground=layers` without the forest, at the usual pose, against its picture of `83b13e6c`: mean
difference 1.01 / 255, 1.2 % of the pixels above 16; the difference image shows it on the moving water, with thin
lines on the cloud outlines, and the ground is black in it.

Captures: 11 files added (9 screenshots proven by their sha256, 1 screenshot and 1 GPU memory report of the
conformance run proven by the listing of before and their creation time), 11 deleted, the folder back to its
previous content.

## Observations

- The C++ side gives the same answers on Apple arm64 as on Linux x86-64 at the eight points, and the forest planted
  from it is the same to the tree: the hash, the noise and the bands hold their bits across the two.
- The default ground's forest was compared there with the binary of before, which the Linux run had not done: the
  same forest.
- Not run: a frame rate or a planting time comparison; a cold cache; the refusals of malformed layered files; a
  C++ answer compared with the picture pixel by pixel (only the trees against the grass, by eye); the ASan
  application binary; the bake tool; the TSan tree.

## References

- `docs/subsystems/graphics/63-layered-materials.md` (§ The rules asked in C++, § Proof, § Known gaps).
- `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp.md` (the Linux run the numbers are compared with).
- `docs/todo/multi-layer-splat-material.md`.
