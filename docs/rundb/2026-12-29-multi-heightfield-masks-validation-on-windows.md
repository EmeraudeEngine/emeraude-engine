---
id: 2026-12-29-multi-heightfield-masks-validation-on-windows
title: The painted masks of a terrain, verified on Windows on two GPUs
date: 2026-12-29
kind: validation
machines:
  - hardware: "Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB + Intel UHD (Raptor Lake-S)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357; Graphics device: 'Intel(R) RaptorLake-S Mobile Graphics Controller' (Integrated GPU device, vendor 0x8086, device 0xa788), driver 'Intel Corporation' (101.7095), driver version 101.7095, Vulkan 1.4.323"
build: Release
heads:
  projet-alpha: main@5ee714bf
  emeraude-engine: develop@efdda897
  emeraude-base: develop@cde7bc58
  projet-alpha.data: main@03cfc00e
idle: not reported (no frame rate, memory nor duration was measured; a clang-tidy check ran beside the launches)
supersedes: []
tags: [validation, windows, terrain, heightfield, masks, clipmap, materials, layered-material, layer-rules, clang-tidy]
---

# The painted masks of a terrain, verified on Windows on two GPUs

## Goal

The four masks a terrain owns, their clipmap and the key `Mask` of a layer (engine `efdda897`, graphics docs
`64-heightfield-masks.md` and `63-layered-materials.md` § The painted masks) were proven on Linux
(`2026-12-29-rtx-3070-ti-heightfield-masks`) and on macOS (`2026-12-29-apple-m6-heightfield-masks-validation`). Do
they build under MSVC and pass the gate; do the NVIDIA and the Intel drivers of Windows accept the array sampler
added to the heightfield set; does the C++ side give the SAME numbers as on Linux?

## Setup

The heads above, the four trees clean before and after. Run by the Windows peer session from a written request;
nothing committed or pushed there, no repository file edited. This file is written from the lines it reported.

- Round 1 (MSVC 14.44, Ninja, `/W4 /WX`; the three trees reconfigured): Release and Debug;
  `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit` (`HEAD~1`: engine `b2469f5d`, the testbed `248f354e`, the
  base `abb0387`).
- Round 2 (Release, window-less, own ports, journal, configuration, cache and CEF folders, settings autosave off,
  `Insert instance layer "VK_LAYER_KHRONOS_validation"` read in each of the five launches): the testbed's
  `terrain`, always with `day-duration=100000,start-phase=25`, the four launches of the macOS run file —
  A. `ground=layers`; B. `ground=layers,paint=Heightmaps/land003-height`;
  C. `ground=layers,forest=false,paint=Does/NotExist`; D. `forest=false,paint=Heightmaps/land003-height` — on the
  NVIDIA device, then A again on the Intel device.

## Results

**Round 1.** Release: 0 error, 0 warning. Debug: 0 error, 0 warning. Gate, exit 1:

```
N/A  include-what-you-use (touched files) (0 s)
FAIL clang-tidy (changed lines) (818 s)
N/A  build (clang) (0 s)
OK   build (GCC Release) (135 s)     [the step's label; it is MSVC there]
OK   touched (0 s)
OK   template guard (every header listed) (0 s)
OK   no direct stream access (9 s)
OK   no direct trigonometric call (13 s)
OK   no local hides a name at namespace scope (19 s)
OK   cppcheck (touched TUs) (869 s)
OK   base tests (Release, sharded) (25 s)
```

clang-tidy 21.1.6, 13 TUs, 8 findings on the changed lines: the one known and left on Linux ("src\Builtin\Terrain.cpp:628:
function 'plantForest' has cognitive complexity of 192 (threshold 25) [readability-function-cognitive-complexity]")
and seven which Linux did not report, all "use designated initializer list to initialize '…'
[modernize-use-designated-initializers]" in `src\Graphics\Geometry\CDLODTerrainResource.cpp`: line 1194
(`VkDescriptorPoolSize`), lines 1478, 1485, 1489, 1494, 1498 and 1580 (`LatticeRect`). The peer notes the same
finding on unchanged lines of that file (196, 785, 792, 808, 1782, 1788, 1792, 1797, 1801), outside the gate's
verdict. cppcheck: 1 + 10 + 2 TUs, 0 finding. Base suite: 3133 passed, 0 failed, 6 skipped. Review list: 271
findings on unchanged lines, not read one by one.

**Round 2.**

| Launch | Exit | `VUID-` (both streams and the journal) | `UNASSIGNED-` | `[Error]` | Scene loaded | Journal closed properly |
|---|---|---|---|---|---|---|
| A | 0 | 0 | 0 | 0 | yes | yes |
| B | 0 | 0 | 0 | 0 | yes | yes |
| C | 0 | 0 | 0 | 5 | no | yes |
| D | 0 | 0 | 0 | 0 | yes | yes |
| A, Intel | 0 | 0 | 0 | 0 | yes | yes |

| Line of the journal | Linux (RTX 3070 Ti) | Windows (RTX 3500 Ada) | Windows (Intel) |
|---|---|---|---|
| A: layers of `Grounds/TerrainLayers` | 6 | 6 | 6 |
| A: trees, cells | 678199, 18173 | 678199, 18173 | the same lines and numbers |
| A: woodland threshold, standable nodes | 0.405808, ~1036800 | 0.405808, ~1036800 | the same |
| A: nodes left bare by the ground | 520660 | 520660 | the same |
| A: forest floor painted | 2246115 points, 13.3814 % of the map | 2246115 points, 13.3814 % of the map | the same |
| A: mask clipmap uploaded | 5120 KiB, 20 copies | 5120 KiB, 20 copies | the same |
| B: the painted zones | (2048 x 2048) give 1 mask(s) | (2048 x 2048) give 1 mask(s) | not run |
| B: trees, cells | 677521, 18148 | 677521, 18148 | not run |
| B: woodland threshold, standable nodes | 0.405471, ~1034464 | 0.405471, ~1034464 | not run |
| B: nodes left bare by the ground | 522402 | 522402 | not run |
| B: forest floor painted | 0 points | 0 points, 0 % of the map | not run |

The other counts of the two summaries are equal too (A: 19101 entities, 51774 instanced visuals, 1485363 nodes bare
by the open land, 2558967 by the altitude, 558799 by the slope, 10837 by a tree already there; B: 19106, 51882,
1480216, 2561607, 559698, 10980).

- C: five `[Error]` lines in each stream, in order: "The painted zones 'Does/NotExist' are not an image of the store
  !", "There is no ground to stand the player on !", "Something went wrong when building the scene !", "Unable to
  create the built-in scene 'terrain' !", "Unable to load the built-in scene 'terrain' !", then the warning "Unable
  to load the requested built-in scene from the command line !". The application was still running when
  `Core.shutdown()` was sent: exit 0.
- D: "[Warning][terrain] The option 'paint' is left aside: the ground has no layer a mask paints (ground=layers gives
  one).", no "mask clipmap" line in the three files, the scene loads with the plain ground.
- The texture report of A: three arrays `Layered/Grounds/TerrainLayers/*` of 6 layers, 8.0156 MiB each on the NVIDIA
  device (total 249.93), 9.375 MiB each on the Intel device (total 290.11). Images compressed during the launch: 3
  in A, 7 in A on the Intel device, 0 in the others.

**The pictures of A** (looked at by the peer: the start view, then three poses of the free camera above the centre
of the map): the forest floor lies under the trees and stops with them, a few metres out; a rim of grass is left in
places between it and the earth; the border is soft and irregular; no square block, no stripe, nothing shifted from
the trees. On the Intel device the same places by eye (mean difference with the NVIDIA picture 4.2 and 5.0 levels
from above, about 19 near the leaves: wind and another lighting lane; not analysed further). B: more floor where
the image paints, no block or shift either.

## Observations

- Every number of the C++ side is equal on Linux, macOS and Windows, to the tree.
- Both Windows drivers accept the `sampler2DArray` at binding 3 of the heightfield set: 0 validation message in
  five launches.
- **The seven clang-tidy findings Linux did not report are all a brace list given to a `std::vector`**
  (`push_back({…})`, a vector built from a list, a list given to a vector parameter). Tried on Linux after this
  run, clang-tidy 21.1.6 with that one check on small files: a brace list given to a plain function, to a
  declaration, to a `std::array`, to a `std::initializer_list` parameter or to a member of a class template of the
  file is reported; the same list given to a `std::vector` of the GNU standard library is not. With the Microsoft
  standard library it is. The gate on Linux cannot see that form; the Windows peer's gate does. They are fixed in
  the tree which follows this run (designated initializers, the five older `LatticeRect` lines of the same pattern
  with them); lines 196, 785, 792 and 808 (other structures, older code) are the recorded baseline.
- The peer notes that in the sun the forest floor is close to the grey of the rock and reads as stony ground more
  than as litter at the start view: the look of the material chosen, for the owner to judge, not a defect of the
  masks. The macOS run made a close remark.
- The arrays are larger on the Intel device (9.375 against 8.0156 MiB), as in the earlier runs of the layered
  material: not explained.

## Not run

B, C and D on the Intel device; an image of several channels (masks 1 and 2); a long camera travel (the clipmap's
incremental updates were exercised by three jumps only); the frame cost of the masks; the Debug binary at run time;
the MCP conformance; AMD.

## References

- Item `docs/todo/multi-layer-splat-material.md`; graphics docs `64-heightfield-masks.md` and
  `63-layered-materials.md`.
- Earlier runs: `2026-12-29-rtx-3070-ti-heightfield-masks` (Linux),
  `2026-12-29-apple-m6-heightfield-masks-validation` (macOS).
