---
id: 2026-12-26-rtx-3070-ti-rendering-octree-removed
title: The rendering octree removed - the logic cycle with 10 000 balls, the physics and the pictures before and after
date: 2026-12-26
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: before = 1d2831e1 (local, on develop@a7e7ca1c); after = 1d2831e1 + the removal (uncommitted when measured)
  emeraude-base: develop@bff6350
idle: true for the logic cycle and the pictures (no build, no other instance, the desktop session open); false for the physics and the scenes (a build beside them), which read no duration
supersedes: []
tags: [scenes, octree, logic-thread, physics, performance]
---

# The rendering octree removed

## Goal

What the filing of the nodes in the rendering octree, which no render list read any more (scenes doc 24), cost to the logic thread, and whether its
removal changes the physics, the pictures or the lifetimes.

## Setup

- Logic cycle: `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, no layer; 3 launches of each version, alternated. Mean of the `logicsTask : N ms`
  lines over the same cycles of each launch.
- Physics: `tools/physics-bench.py` of projet-alpha (`collision-debug`, 30 s of simulation recorded at every cycle), one launch of each, compared cycle by cycle.
- Scenes: `VK_LAYER_KHRONOS_validation` proven loaded, one instance, nine scenes one after the other: `game-logic` (with `spawn-explosion`), `city`, `citadel`,
  `balls-of-steel`, `light-and-shadow-debug`, `collision-debug`, `labyrinth`, `reflexion-debug`, `default`.
- AddressSanitizer: `game-logic` with 3 explosions then `city`; `citadel` then `balls-of-steel`. ThreadSanitizer (Debug, llvmpipe, deadlock detection on): `game-logic`
  with 2 explosions, a pause, then `city`; `balls-of-steel` with 1500 balls, a pause, then `collision-debug`.
- Pictures: 2 launches of 4 captures of each version, the camera each scene starts with.

## Results

Mean length of a logic cycle, ms:

| Launch | Cycles 11 to 40 | 41 to 80 | 81 to 120 |
|---|---|---|---|
| before | 178.8, 178.0, 181.4 | 184.5, 182.1, 187.4 | 215.7, 212.6, 218.0 |
| after | 158.6, 157.6, 159.1 | 161.5, 160.2, 161.4 | 192.9, 193.5, 194.0 |
| medians | -11.3 % | -12.5 % | -10.3 % |

Physics: 406 quantities compared, 0 differs.

Scenes: exit 0, 0 `VUID-`. AddressSanitizer: 0 error; the 4 blocks (about 2.3 KB) libdbus leaks are there in every earlier run too. ThreadSanitizer: 0 report.

Pictures, mean difference of a pixel out of 255 (closest pair, then median of the pairs):

| Scene | Before against before | After against after | After against before |
|---|---|---|---|
| `citadel` | 0.100, 0.141 | 0.093, 0.133 | 0.018, 0.133 |
| `sponza` | 0.558, 0.801 | 0.644, 0.790 | 0.436, 0.800 |
| `light-and-shadow-debug` | 0.016, 0.057 | 0.023, 0.055 | 0.029, 0.055 |

The two versions differ as much as two captures of one of them.

## Observations

- The gain is larger than the one of the earlier trial (177 to 185 ms, then 169 to 172, run `2026-12-26-rtx-3070-ti-draw-table-of-the-nodes`). The
  difference between the two was not looked into.
- What remains of the cycle is the physics octree (item `octree-refiling-saturates-the-logic-thread`).

## References

- Scenes docs 24 § *The rendering octree is gone* and 30.
