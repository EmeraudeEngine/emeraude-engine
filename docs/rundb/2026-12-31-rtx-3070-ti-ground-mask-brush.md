---
id: 2026-12-31-rtx-3070-ti-ground-mask-brush
title: A brush paints the masks of a terrain in place, in tiles, and uploads what it changed
date: 2026-12-31
kind: validation
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@13fd5edf with the two commands of the testbed which carry this file's lot
  emeraude-engine: develop@e4a4d426 with the change which carries this file
  emeraude-base: develop@d9c5f09
  projet-alpha.data: main@7838898
idle: false
supersedes: []
tags: [validation, measurement, terrain, masks, layered-material, brush, console, memory]
---

# A brush paints the masks of a terrain in place, in tiles, and uploads what it changed

## Goal

The masks of a terrain were given whole (5 MiB uploaded at each change, 85 MiB kept in memory for 16 km at 4 m).
They are now held in tiles shared by pointer, and a brush paints them in place. Does a stroke show where it was
painted, does the C++ side read it, what does it upload and hold, is it undone by erasing, and does a saved set come
back as it was?

## Setup

Demo `terrain` of the testbed, options `forest=false,start-phase=25,day-duration=100000` (the default ground: the
layered material, masks of 4 m, 4 097 points a side). Window-less (1280 x 720), the validation layer inserted,
folders and ports of its own, the exposure pinned (f/11, 0.008 s, ISO 100). The camera in free flight 22 m above the
ground at (782, 1752), looking at (770, 1738): a grass slope, a beach and the sea at the lower left. The pictures
are compared on the crop (520, 150)-(1280, 720), ground only (433 200 pixels): the sea moves.

One launch, the commands in this order, a picture after each stage:

1. `getGroundLevel(770, 1738)`, two pictures one second apart;
2. `paintGroundMask(3, 1.0, 10.0, 770, 1738)` (a dab of gravel);
3. `paintGroundMask(0, 1.0, 5.0, 756, 1726, 784, 1750, 0.5, 1.0)` (a stroke of forest floor);
4. `Stage.saveGroundMasks("brush-proof")`;
5. `paintGroundMask(3, 0.0, 16.0, 770, 1738, 770, 1738, 1.0, 1.0)` and
   `paintGroundMask(0, 0.0, 8.0, 756, 1726, 784, 1750, 1.0, 1.0)` (erasing), then the first of them again;
6. `Stage.loadGroundMasks("brush-proof")`;
7. dabs of 30 m beyond a corner (-100 000, -100 000), at (10 000 000, 0) and at the edge (8 192, 0);
8. the refusals.

A second launch loaded the saved set and saved it under another name. A third ran `tools/mcp-conformance.py`. The
machine was not at rest (another session's builds): nothing here is a timing.

## Results

Every launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, "layer inserted", the journal closed properly.

| Stage | `masks` at (770, 1738) | Layer shown there (`share` 1) | Tiles | Bytes held | Bytes uploaded since the load |
|---|---|---|---|---|---|
| before | [0, 0, 0, 0] | `Grounds/Mud001` | 4 207 | 69 024 864 | 7 507 968 |
| the dab | [0, 0, 0, 1] | `Grounds/gravels001` (`painted` 1) | 4 210 | 69 074 016 | 7 508 140 (+172) |
| the stroke | [0.984, 0, 0, 1], read at (771, 1739) | `Grounds/gravels001`; `Grounds/Forest001` `painted` 0.984, share 0 | 4 210 | 69 074 016 | 7 508 716 (+576) |
| erased | [0, 0, 0, 0] | `Grounds/Mud001` | 4 207 | 69 024 864 | 7 509 464 (+748) |
| loaded | [0.978, 0, 0, 1] | `Grounds/gravels001` | 4 210 | 69 074 016 | 12 752 344 (+5 242 880) |

- The dab: `{"points":16,"zone":{"lowX":764,"lowZ":1732,"highX":776,"highZ":1744}}`. The stroke:
  `{"points":28,"zone":{"lowX":752,"lowZ":1724,"highX":788,"highZ":1752}}`. Each erasing stroke answers the same
  count and zone; the first one again: `{"points":0,"zone":null}`.
- After the stroke, `masks` at (771, 1739): 0.983823538. The saved picture holds 255, 244, 244 and 255 at the four
  points around it, which read between them at that place give 0.98382; the law of the brush gives the same four
  numbers.
- The pictures, on the crop (pixels above 8 levels of 255, mean absolute difference):

| Pair | Pixels above 8 | Mean |
|---|---|---|
| before, before again | 0 | 0.165 |
| before, the dab | 40 561 | 2.829 |
| the dab, the stroke | 51 228 | 3.094 |
| before, erased | 0 | 0.153 |
| the stroke, loaded | 0 | 0.175 |

  Seen: a round patch of gravel on the grass, a band of forest floor across it, the gravel over the band where both
  are painted; their outlines follow the heights of the textures, not a circle.
- The save: `{"cells":4096,"files":["mask-0.png","mask-3.png"],...}` (16 447 and 858 163 bytes; the masks 1 and 2 are
  empty and have no file). Loaded then saved under another name: the two pairs of pictures are equal point for
  point (0 point of 4 097 x 4 097 differs, in each mask).
- The border: beyond the corner and at 10 000 km `{"points":0,"zone":null}`; at the edge
  `{"points":96,"zone":{"lowX":8164,"lowZ":-28,"highX":8192,"highZ":28}}`, then `masks` [0, 0, 0, 1] at (8 191, 0).
- The refusals: "Argument 'mask' expects 0 to 3, got '4'.", "Argument 'value' expects 0 to 1, got '1.5'.", "The
  radius is a finite number greater than 0 !", "The end of a stroke is given by toX and toZ together, or not at all
  !", "'../outside' is not a folder name of the saved masks !", the same for an absolute path, "No masks are saved
  under 'no-such-set' !".
- MCP conformance: "2535 checks passed, 0 failed."
- The series taken again after the rewrite the static analysis asked for (the pyramid's halving in three stages,
  the brush as a class): the 20 values read are equal, the saved pictures have the same sizes, and no pixel of the
  crop differs by more than 8 levels between the two series (means 0.17 to 0.19, the floor); exit 0, 0 `VUID-`.

## Observations

- A stroke uploads hundreds of bytes where a whole set uploads 5 MiB, and creates three tiles (48 KiB) which
  erasing gives back.
- The 7.5 MiB uploaded before any stroke are the first upload (5 MiB) and the windows which moved when the camera
  was placed: the clipmap following the view, as before this lot.
- 4 207 tiles of the 5 728 the pyramid can hold exist in this scene: the drainage mask of the testbed is computed
  over the whole map. Held in tiles the masks take 65.8 MiB; stored whole they took 85.4 MiB.
- At 4 m a dab of 10 m is 16 points: the brush is as fine as the masks are.
- A first series aimed at a place under the sea: nothing to read in its pictures, its numbers agree with this one.

## References

- Item `multi-layer-splat-material` (what remains, 1: the brush); graphics doc `64-heightfield-masks.md` § The
  brush, § Known gaps.
- Runs `2026-12-29-rtx-3070-ti-heightfield-masks` (the masks given whole).
