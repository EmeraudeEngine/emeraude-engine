---
id: 2026-12-26-apple-m6-rendering-octree-removed
title: The rendering octree removed, on Apple M6 - the logic cycle with 10 000 balls, the physics and nine scenes before and after
date: 2026-12-26
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (Debug compiled only)
heads:
  projet-alpha: before = main@d9fcc0d6; after = main@3c9886d2
  emeraude-engine: before = develop@a7e7ca1c + the CyclePacer change (the code of cfa96a03); after = develop@e357ab16
  emeraude-base: before = develop@bff6350; after = develop@1026c92
  projet-alpha.data: main@4972705
idle: false (nothing else launched, load about 2, but the animated wallpaper of macOS, 5 to 15 % of one core and a video decoded, and a terminal, about 13 %, ran the whole time on both sides)
supersedes: []
tags: [macos, scenes, octree, logic-thread, physics, performance, validation]
---

# The rendering octree removed, on Apple M6

## Goal

Whether the removal measured on Linux (`2026-12-26-rtx-3070-ti-rendering-octree-removed`) gives the same on macOS: a shorter logic cycle, the same physics, no
validation error.

## Setup

- `--window-less`, CEF disabled for the scenes. The engine each side loads was read with `lsof`. Both sides hold `PlatformSpecific::CyclePacer`: what differs is the
  octree, and the commits published between the two heads.
- Logic cycle: `balls-of-steel` with `balls=10000,lighting=false`, no layer, 3 launches of each version, alternated. Mean of the `logicsTask : N ms` lines, counted
  from the first one of the journal. "Fast" is the median share of the process's CPU cycles on the fast cores.
- Physics: `tools/physics-bench.py` of projet-alpha, one launch of each, `--compare`.
- Scenes: `VK_LAYER_KHRONOS_validation` proven loaded in each, one launch per scene: `game-logic` (3 `spawn-explosion`), `city`, `citadel`, `balls-of-steel`,
  `light-and-shadow-debug`, `collision-debug`, `labyrinth`, `reflexion-debug`, `default`.

## Results

Builds: Release and Debug, 246 steps each, 0 error, 0 warning, `-Wdocumentation` included.

| Launch | Cycles 11 to 40, ms | 41 to 80 | 81 to 120 | Fast | Images/s |
|---|---|---|---|---|---|
| before 1 | 130.6 | 141.5 | 181.7 | 91 % | 322.8 |
| after 1 | 121.8 | 132.3 | 173.7 | 92 % | 317.4 |
| before 2 | 138.1 | 148.8 | 191.9 | 91 % | 325.9 |
| after 2 | 124.3 | 136.1 | 179.2 | 91 % | 320.3 |
| before 3 | 143.8 | 158.1 | 203.5 | 91 % | 327.2 |
| after 3 | 125.8 | 138.2 | 184.3 | 91 % | 323.5 |
| means | 137.5 to 124.0 (-9.8 %) | 149.5 to 135.5 (-9.3 %) | 192.4 to 179.1 (-6.9 %) | | |

Physics: 58 stations, 6 quantities each, 1800 common cycles: 348 quantities compared, 0 differs.

Scenes: nine times exit 0, 0 `VUID-`, 0 `[Error]`, 0 contract violation, no `CyclePacer` warning, the journal closed properly.

Pace, `city`, about 30 s: before 60.01 cycles/s, after 60.01 and 60.00, no late cycle; 56.2 images/s, then 56.0 and 56.3.

`gate.py commit` over the lot: the base suite 3104 passed, 0 failed, 5 skipped; clang-tidy 0 on the changed lines (32 TUs); template guard, direct-io,
portable-math and hidden-names OK; cppcheck 0 finding then stopped on `ContactManifold.hpp:343` (known): not a clean pass; the clang tree of AddressSanitizer does
not exist on this machine: not run; include-what-you-use FAIL on 10 engine and 3 projet-alpha files, not compared with a run before the lot.

## Observations

- "After" is shorter in every pair, but both sides get slower from launch to launch, "before" more than "after": the first pair alone gives -6.7 % over the cycles 11
  to 40, the third -12.5 %. The cause was not looked for; the size of the gain is less certain than its sign.
- 1 to 2 % fewer images per second after, in the three pairs. The cause was not looked for.
- `city` gave 73 images/s in `2026-12-26-apple-m6-cycle-pacer` and gives 56 here on both sides. The wallpaper is suspected, not proven: the images per second of this
  run are not to be compared with those of another one.
- ⚠️ A correction of the Linux run: it says "406 quantities compared". The right count is 348 (58 stations, 6 quantities); the total line of each station had been
  counted as a seventh one. Its result, 0 differs, does not change.

## References

- Scenes doc 24 § *The rendering octree is gone*.
- `2026-12-26-rtx-3070-ti-rendering-octree-removed`, `2026-12-26-apple-m6-cycle-pacer`.
