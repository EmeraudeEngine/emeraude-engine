---
id: 2026-12-29-apple-m6-heightfield-masks-validation
title: The painted masks of a terrain, verified on macOS
date: 2026-12-29
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@5ee714bfd2f6
  emeraude-engine: develop@efdda897961f
  emeraude-base: develop@cde7bc58b5e2
  projet-alpha.data: main@03cfc00e80f8
idle: not reported (no frame rate, memory nor duration was measured)
supersedes: []
tags: [validation, macos, terrain, heightfield, masks, clipmap, materials, layered-material, layer-rules]
---

# The painted masks of a terrain, verified on macOS

## Goal

The four masks a terrain owns, their clipmap and the key `Mask` of a layer (engine `efdda897`, graphics docs
`64-heightfield-masks.md` and `63-layered-materials.md` § The painted masks) were written and proven on Linux
(`2026-12-29-rtx-3070-ti-heightfield-masks`). Do they build under AppleClang and pass the gate; does MoltenVK
accept the array sampler added to the heightfield set; does the C++ side (an image stretched into a mask, read
between its points, given to the rules) give on Apple arm64 the SAME numbers as on Linux x86-64?

## Setup

The heads above, trees clean. Run by the macOS peer session from a written request; nothing committed or pushed
there. This file is written from the lines it reported.

- Round 1: the Release, Debug and ASan application trees reconfigured (a new source) and built; `-fsyntax-only
  -Wdocumentation -Werror` on the touched units and those which directly include a touched header;
  `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit`.
- Round 2 (Release, window-less, own configuration, cache and CEF folders, ports 7780 / 17779, settings autosave
  off, `Insert instance layer "VK_LAYER_KHRONOS_validation"` read in each launch): four launches of the testbed's
  `terrain`, always with `day-duration=100000,start-phase=25`:
  - A. `ground=layers` (the forest writes its floor into the mask 0);
  - B. `ground=layers,paint=Heightmaps/land003-height` (the heightmap of the terrain used as a painted image: a
    grey image, one mask, read by the forest in C++);
  - C. `ground=layers,forest=false,paint=Does/NotExist`;
  - D. `forest=false,paint=Heightmaps/land003-height` (the default ground).

The values expected are those of Linux (RTX 3070 Ti, the same heads): A is launch 4 of the Linux run file; B was
run there after that file was written, for this request (0 `VUID-`, exit 0), and its lines are in the table below.

## Results

**Round 1.** Release, Debug and the ASan application tree: exit 0, 0 error, 0 warning each. `-Wdocumentation
-Werror`: 122 units, 0 failed. Gate: every step OK but two —

- clang-tidy FAIL on the one finding known and left on Linux: "src/Builtin/Terrain.cpp:628: function 'plantForest'
  has cognitive complexity of 192 (threshold 25) [readability-function-cognitive-complexity]"; 13 TUs, no other
  finding on the changed lines (240 on unchanged lines in the review list, not read one by one);
- "build (clang)" ENV: that machine has no such tree, as in the earlier runs.

include-what-you-use judged nothing ("21 touched shared file(s) not judged here: Linux decides for them").
cppcheck: 1 + 9 + 2 TUs, 0 finding. The base suite (its own last commit re-checked, not part of the lot): 3137
passed, 0 failed, 5 skipped, 3142 of 3142.

**Round 2.** Each launch: exit 0, 0 `ID:VUID-`, "Log file closed properly".

| Line of the journal | Linux (RTX 3070 Ti) | macOS (Apple M6) |
|---|---|---|
| A: layers of `Grounds/TerrainLayers` | 6 | 6 |
| A: trees, cells | 678199, 18173 | 678199, 18173 |
| A: woodland threshold, standable nodes | 0.405808, ~1036800 | 0.405808, ~1036800 |
| A: nodes left bare by the ground | 520660 | 520660 |
| A: forest floor painted | 2246115 points, 13.3814 % of the map | 2246115 points, 13.3814 % of the map |
| A: mask clipmap uploaded | 5120 KiB, 20 copies | 5120 KiB, 20 copies |
| B: the painted zones | (2048 x 2048) give 1 mask(s) | (2048 x 2048) give 1 mask(s) |
| B: trees, cells | 677521, 18148 | 677521, 18148 |
| B: woodland threshold, standable nodes | 0.405471, ~1034464 | 0.405471, ~1034464 |
| B: nodes left bare by the ground | 522402 | 522402 |
| B: forest floor painted | 0 points (the count is of points which were at zero) | 0 points |
| B: mask clipmap uploaded | 5120 KiB, 20 copies | 5120 KiB, 20 copies |

The other counts of the two summaries are equal too (A: 19101 entities, 51774 instanced visuals, 1485363 nodes
bare by the open land, 2558967 by the altitude, 558799 by the slope, 10837 by a tree already there; B: 19106,
51882, 1480216, 2561607, 559698, 10980). `[Error]` lines: 0 in A, B and D.

- C: five `[Error]` lines, all of the refusal: "The painted zones 'Does/NotExist' are not an image of the store !",
  "There is no ground to stand the player on !", "Something went wrong when building the scene !", "Unable to
  create the built-in scene 'terrain' !", "Unable to load the built-in scene 'terrain' !". The application stayed
  up without a scene (it still answered the console 15 s later) and `Core.shutdown()` ended it with exit 0.
- D: one `[Warning]` "The option 'paint' is left aside: the ground has no layer a mask paints (ground=layers gives
  one).", no "mask clipmap uploaded" line, the scene loaded.
- The three array textures (A and B): BC7 sRGB, BC5, BC7, 6 layers, 8.0625 MiB each. The mask clipmap has no line
  of its own in `getTextureMemory()`.

**The pictures of A** (looked at by the peer: straight above a grove from 160 m, at a slant from 90 m, above a
dense wood, and two poses of the earlier lot): the floor lies under the trees and around the trunks, isolated
trees included, over a few metres; its border is irregular and interlocks with the grass and the earth; no square
block, no stripe, no shift against the trunks. Against the picture of the earlier lot at the same pose the grass
between the trees is replaced by the floor inside the woods; clearings, rock and shore did not move. B: the floor
over a large part of the summits and slopes, as a heightmap used as a mask should give.

## Observations

- Every number of the C++ side is equal on the two architectures: the image stretched into the mask
  (`HeightfieldMasks::setChannel()`), the reading between its points (`sample()`) and the rules given the masks
  (`LayerRules::weights()`) decide the same nodes, to the tree.
- MoltenVK accepts the `sampler2DArray` at binding 3 of the heightfield set: 0 validation error in four launches.
- The peer notes that from above a dense sunlit wood the automatic exposure rises and the floor looks light, with
  near-white chips which are in the texture itself: the look of the material chosen, for the owner to judge, not a
  defect of the masks.
- `getTextureMemory()` does not list the mask clipmap (it is counted in the Geometry family of the GPU memory
  ledger, as the height clipmaps are).
- Not run there: any frame rate, memory or planting time; an image with several channels and a mask other than 0;
  the camera moving over a long distance (the clipmap following it: the poses were teleports); the place of a
  painted edge; malformed files; the ASan application binary.
- The peer's captures folder is back to its content of before (13 files added, 13 deleted, each proven).

## References

- Linux run `2026-12-29-rtx-3070-ti-heightfield-masks`; graphics docs `64-heightfield-masks.md`,
  `63-layered-materials.md`; item `docs/todo/multi-layer-splat-material.md`.
