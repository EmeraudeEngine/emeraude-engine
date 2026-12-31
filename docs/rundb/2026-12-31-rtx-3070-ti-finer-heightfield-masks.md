---
id: 2026-12-31-rtx-3070-ti-finer-heightfield-masks
title: The masks of a terrain get finer levels of their own around the camera, held in tiles where something was painted
date: 2026-12-31
kind: validation
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@235f1bde with the testbed's side of this file's lot (the option, the saved fine tiles); the binary of before is main@235f1bde itself; the first four launches ran on main@8c64dd82 with the same change and the fix of 4158c121
  emeraude-engine: develop@29afdc7f with the change which carries this file; the binary of before is develop@29afdc7f itself; the first four launches ran on develop@cc55d477 with the same change
  emeraude-base: develop@1fd32bbb
  projet-alpha.data: main@7838898
idle: false
supersedes: []
tags: [validation, measurement, terrain, masks, layered-material, brush, clipmap, memory]
---

# The masks of a terrain get finer levels of their own around the camera, held in tiles where something was painted

## Goal

The masks of a terrain had one fineness, 4 m on the testbed's 16 km, and their clipmap followed the centres of the
heights' levels. They now have finer levels of their own around the camera (two here: 2 m and 1 m), held on the
processor only where a stroke passed. Is a terrain without fine levels exactly what it was? Does a ground painted at
4 m look the same through fine levels? Is a path of 2 m drawn, read back, saved, loaded, kept across a long jump?
What does it hold and upload, and what does a fine level cost the processor?

## Setup

Demo `terrain` of the testbed, options `forest=false,start-phase=25,day-duration=100000`, and `mask-detail=0` for
the launch without fine level (the default is 2). Window-less (1280 x 720), the validation layer inserted, folders
and ports of its own, the exposure pinned (f/8, 0.008 s, ISO 100). The camera in free flight 22 m above the ground
at (782, 1752), looking at (770, 1738). Pictures compared on the crop (520, 150)-(1280, 720), ground only (433 200
pixels): pixels whose largest channel difference is above 8 of 255, and the largest difference.

Four launches, one after the other:

1. the new binary, two fine levels: two pictures; `paintGroundMask(3, 1, 1, 756, 1726, 784, 1750, 1, 1)` (a path
   of 2 m); `getGroundLevel()` across it every 0.5 m; a picture; the testbed's `Stage.saveGroundMasks`; the same
   stroke at value 0; a picture; `Stage.loadGroundMasks`; a picture; the camera 3 km away, then back; a picture;
   `paintGroundMask(0, 1, 60, 970, 1738)`, timed through the console;
2. the new binary, `mask-detail=0`: two pictures, `paintGroundMask(3, 1, 10, 770, 1738)`, a picture,
   `paintGroundMask(0, 1, 5, 756, 1726, 784, 1750, 0.5, 1)`, a picture (the two strokes of the brush's run);
3. the binary of before, the same commands as 2;
4. the new binary, two fine levels, the same commands as 2.

The machine was not at rest (another session's instances of a physics bench ran at times beside the first launch):
the answers and the pictures within one launch do not depend on it; no frame time is reported.

The processor's side alone: a scratch program which includes `HeightfieldMasks` compiled with the flags of the
engine's unit (Release, no sanitizer), 2 652 checks; and a timing program of the same kind (4 096 cells, 2 fine
levels, a mask written every third and fifth point of the base), the machine at rest (load 1.1), three runs.

## Results

Every launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the validation layer inserted, the journal closed
properly. Journal: `Terrain 'TerrainSceneFloorCDLOD': mask clipmap uploaded (7 levels, 2 of them fine, 7168 KiB, 28 copies).`

Launches 2, 3 and 4 (`maskStore` of `getGroundLevel(770, 1738)`, then the strokes):

| | Before (3) | New, no fine level (2) | New, two fine levels (4) |
|---|---|---|---|
| tiles / bytes held | 4 207 / 69 024 864 | 4 207 / 69 024 864 | 4 207 / 70 430 594 |
| uploaded once at the pose | 7 507 968 | 7 507 968 | 11 702 272 |
| dab of 10 m: points, zone | 16, (764, 1732)-(776, 1744) | the same | 301, (761, 1729)-(779, 1747) |
| dab: bytes uploaded | 172 | 172 | 2 220 |
| mask 3 at 9 m from the centre | 0.206862748 | 0.206862748 | 0.105882354 |
| stroke of 5 m: points, zone | 28, (752, 1724)-(788, 1752) | the same | 433, (752, 1722)-(788, 1754) |
| stroke: bytes uploaded | 576 | 576 | 6 856 |
| mask 0 at (771, 1739) | 0.983823538 | 0.983823538 | 1 |
| tiles after the strokes | 4 210 | 4 210 | 4 216 (6 fine) |

| Pictures | Pixels above 8 | Largest |
|---|---|---|
| two pictures of one launch (3 / 2 / 4) | 0 / 0 / 0 | 5 / 6 / 5 |
| before against new without fine level: nothing painted, the dab, the stroke | 0, 0, 0 | 3, 2, 2 |
| before against new with two fine levels: nothing painted | 0 | 4 |
| the same, with the dab, with the stroke (painted at 1 m against 4 m) | 5 253, 15 800 | 99, 120 |

Launch 1:

| Stage | points | tiles (fine) | bytes held | bytes uploaded since the stage before |
|---|---|---|---|---|
| at the pose | | 4 207 (0) | 70 430 594 | |
| the path | 77, (756, 1726)-(784, 1750) | 4 215 (5) | 70 561 666 | 4 156 |
| erased | 77 | 4 212 (5) | 70 512 514 | 4 156 |
| loaded | | 4 215 (5) | 70 561 666 | 7 340 032 |
| 3 km away | | | | 4 308 992 |
| back | | | | 4 308 992 |
| a dab 120 m wide | 11 033, (911, 1679)-(1029, 1797) | 4 229 (16) | 70 791 042 | 77 388 |

The mask 3 across the path, every 0.5 m from 4 m on one side to 4 m on the other: before `0 ×17`; with the path
`0 0 0 0 0 0.02 0.506 0.876 1 0.876 0.506 0.02 0 0 0 0 0`; erased `0 ×17`; loaded, the values of the path.
The saved set: `mask-3.png`, `fine-tiles.png`, `fine-tiles.json` (`fineLevels` 2, `fineTiles` 5). The dab 120 m
wide answered in 0.012 s through the console.

| Pictures of launch 1 | Pixels above 8 | Largest |
|---|---|---|
| two pictures of before | 0 | 4 |
| before / the path | 21 540, inside (598, 194)-(736, 719) | 154 |
| before / erased | 0 | 5 |
| the path / loaded | 0 | 3 |
| loaded / back from 3 km | 0 | 2 |

The scratch checks: `2652 checks, 0 failed`. The timings (median of three runs, one thread):

| | Finest level (1 m) | Next (2 m) | Base (4 m) and coarser |
|---|---|---|---|
| a window of 512 x 512 texels | 12.8 ms (49 ns a texel) | 8.0 ms (31 ns) | 0.5 ms (2 ns) |
| a strip of 8 x 512 texels | 0.23 ms | 0.13 ms | 0.01 to 0.03 ms |

`buildPyramid()` 252 ms (measured under load); `editableCopy()` 0.57 ms; a path of 44 points 1.2 ms; a dab 120
points wide 3.0 ms, 0.64 ms again over its tiles; a window of the finest level over painted tiles 11.2 ms.

**After the gate's corrections** (the points of a level passed as a structure, no change of behaviour meant), on
the build which carries this file, seven launches:

- launches 1 and 2 again: every answer equal to the ones above, the pictures within the floor (the picture of the
  path against the earlier one: 0 pixel above 8, largest 4; without fine level against the binary of before: 0
  pixel, largest 4, 3 and 3);
- a set saved with the path (two fine levels), then loaded into a launch with `mask-detail=0`:
  `"fineTilesLeftAside":"saved for masks of 4096 cells with 2 fine level(s), the ground has 4096 cells with 0"`,
  files `mask-3.png` alone, `getGroundLevel(770, 1738)`: masks [0, 0, 0, 0.300000012], tiles 4 210, fineTiles 0;
  `Stage.loadGroundMasks("no-such-set")`: `No masks are saved under 'no-such-set' !`;
- `mask-detail=3` and `mask-detail=-1`: `The built-in scene 'terrain' is not loaded : the option 'mask-detail'
  expects 0 to 2, got '3'` (and `'-1'`), the application left running without a scene, exit 0 at its stop;
- `tools/mcp-conformance.py` on a launch with two fine levels: `2554 checks passed, 0 failed.`

Seven launches: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, the journal closed properly; 0 `[Error]` but the two lines of
each refused option. Ten pictures and the two files of the conformance bench deleted from the captures folder (by
hash, the two last by their absence before and their time), the saved set and its folder deleted from the user's
data folder: both back to what they held.

## Observations

- A first launch of the series, taken while a gate was building and two other instances held video memory, got no
  answer from the console in 30 s (the journal shows the video memory at its budget and gaps of 6 to 45 s). It is
  not counted. The same launch on a quieter machine answers in order.
- A first version of the series, with the day running, gave pictures which differ everywhere from one stage to the
  next (the light changes): the day must be stopped (`day-duration=100000`) for any comparison of this scene.
- With the forest, the masks hold 4 579 tiles at this place of the run (the floor of the forest is a mask); without
  it, 4 207, the number of the brush's run.
- A dab of 10 m is 16 points at 4 m and 301 at 1 m: the same round shape, drawn by its own points instead of by the
  bilinear read of 16.
- A fine level is read point by point through the coarser ones: 10 to 25 times the time of a base level for a whole
  window. It is paid once at a jump (about 21 ms for the two fine levels), and 0.2 ms each time the finest window
  moves by its step of 8 m.

## References

- Item `docs/todo/multi-layer-splat-material.md` (owner, 2026-12-31: "Niveaux propres près caméra", "Tuiles fines où
  l'on peint").
- `docs/subsystems/graphics/64-heightfield-masks.md` § The finer masks, § The clipmap of masks, § Traps.
- Earlier runs: `2026-12-31-rtx-3070-ti-ground-mask-brush`, `2026-12-29-rtx-3070-ti-heightfield-masks`.
