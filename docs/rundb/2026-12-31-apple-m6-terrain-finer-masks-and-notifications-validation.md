---
id: 2026-12-31-apple-m6-terrain-finer-masks-and-notifications-validation
title: The finer masks of a terrain and what it tells its observers, built and run on macOS
date: 2026-12-31
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS (version not reported by the run)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@4ae6443df61545c9e23ae3a9605950495ffeaa77
  emeraude-engine: develop@e0e21e2cf346dd42065fc10a64e7d6c773586ad0
  emeraude-base: develop@a75349e50ecdc8d80fa9305ee0dda0f506c1996b
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: unknown
supersedes: []
tags: [validation, terrain, masks, brush, clipmap, notifications, console, mcp, macos]
---

# The finer masks of a terrain and what it tells its observers, built and run on macOS

## Goal

Do the lots of `2026-12-31-rtx-3070-ti-terrain-masks-notifications` and of the finer masks (levels of their own around
the camera, fine tiles where something was painted) compile on macOS without a warning, and do the masks answer
there the numbers they answer on Linux?

## Setup

- The protocol of the Linux runs, sent to the macOS peer session: four rounds, nothing committed there. This file
  holds rounds 1 to 3; round 4 (the forest of the testbed, which observes the terrain) is the testbed's run
  `2026-12-31-apple-m6-terrain-forest-follows-the-brush-validation`.
- Apple clang, arm64, Ninja, reconfigured; Release then Debug.
- Round 2: the testbed's `terrain`, Release, window-less, the validation layer proven inserted, its own ports,
  folders and settings copy, the exposure pinned f/8, 0.008 s, ISO 100; the body 22 m above the ground at (782, 1752),
  looking at (770, 1738). The lane is the screen-space one (no ray tracing on this device). Launch A: `forest=false,start-phase=25,day-duration=100000,mask-detail=0`;
  launch B: the same without `mask-detail` (two fine levels, 1 m).
- Round 3: `tools/mcp-conformance.py` on a window-less `terrain`, launch B's options.

## Results

- Release: exit 0, 0 error, 0 warning. Debug: exit 0, 0 error, 0 warning.
- The foundation's suite, Release: 3569 ran, 3564 passed, 5 skipped, 0 failed (Linux: 3570 ran, 3566 passed, 4 skipped).
- Launch A, a ground without fine level: every number of the brush's round (store of 4207 tiles, 69 024 864 bytes,
  7 507 968 uploaded; 16 points, 4210 tiles, 69 074 016 bytes, +172, 0.206862748 at (779, 1738); 28 points,
  `[0.983823538,0,0,1]`, +576).
- Launch B: `"fineLevels":2`, `"fineTiles":0`, 70 430 594 bytes, 11 702 272 uploaded; the journal holds "mask clipmap
  uploaded (7 levels, 2 of them fine, 7168 KiB, 28 copies)". The path of 2 m: 77 points, 4215 tiles, 5 fine tiles,
  70 561 666 bytes, +4156; mask 3 every half metre across it: 0 0 0 0 0 0.02 0.506 0.876 1 0.876 0.506 0.02 0 0 0 0 0.
- The saved set: `mask-3.png` 858 202 bytes `c825889e…`, `fine-tiles.png` 373 bytes `e200ac81…` (1280 × 64),
  `fine-tiles.json` 95 bytes `6e9377f3…`: Linux's sizes and sha256, the same JSON text.
- The path erased: 77 points, `[0,0,0,0]`, 4212 tiles, 5 fine tiles kept, 70 512 514 bytes, +4156. The set loaded:
  `[0,0,0,1]`, 4215 tiles, +7 340 032, the 17 values again. The camera 3000 m away then back: +4 308 992 twice. The
  wide stroke: 11 033 points, `[1,0,0,0]`, 4229 tiles, 16 fine tiles, 70 791 042 bytes, +77 388.
- `mask-detail=3` and `mask-detail=-1`: refused with the sentence of Linux, the application stays up without a scene,
  `Core.shutdown()`, exit 0.
- A set with fine tiles loaded into a ground without: `["mask-3.png"]` alone, the `fineTilesLeftAside` sentence,
  `[0,0,0,0.300000012]`, 4210 tiles, 0 fine tile; "No masks are saved under 'no-such-set' !".
- The pictures, crop (520,150)-(1280,720), pixels whose largest channel difference is above 8 of 255, then the largest
  difference: A-0/A-0b 0, 3; B-0/B-0b 0, 3; A-0/B-0 0, 2; B-0/B-1 21 585 inside (598,194)-(736,719), 157; B-0/B-2 0, 4; B-1/B-3 0, 3; B-3/B-4 0, 4. The picture of the path, as the peer describes it: one thin continuous strip of grey and rust gravel across the slope, its edges slightly irregular; no dots, no wide band.
- MCP conformance: "2574 checks passed, 0 failed."
- Every launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, "Log file closed properly"; `[Error]` lines: 0, but for the expected one of each refused load (once in the console output, once in the journal).
- The abort of `terrain` at its load fixed by the testbed's `4158c121` was never seen on this machine.
- Clean-up by the peer: 12 files deleted from the captures folder (10 by sha256, the 2 of the conformance bench by the listing of before and their creation time); the two saved sets and the `ground-masks` folder deleted (the peer's run of the morning had created it).

## Observations

- Every number is Linux's, the saved files to the byte.
- Not run: A frame time; a Debug instance.

## References

- `docs/subsystems/graphics/64-heightfield-masks.md`, `docs/todo/multi-layer-splat-material.md`.
- The Linux runs: `2026-12-31-rtx-3070-ti-terrain-masks-notifications`, and the finer masks' own run of the same day.
