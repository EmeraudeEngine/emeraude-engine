---
id: 2026-12-26-rtx-3070-ti-physics-octree-index-and-pair-boxes
title: The physics octree knows the sector of each body, the box of a body is computed once per step - the logic cycle before and after
date: 2026-12-26
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release (with frame pointers and debug information for the profile)
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: develop@bc25d498, without and with the change (not committed yet at the time of the run)
  emeraude-base: develop@1026c92
idle: true for the durations (the desktop session open, no build, no other instance; another instance ran at the very start of the launch that was profiled, over a minute before the profile); false for the physics, the scenes and the sanitizers, which read no duration
supersedes: []
tags: [performance, cpu, logic-thread, octree, physics, broad-phase]
---

# The physics octree knows the sector of each body, the box of a body is computed once per step

## Goal

The two first costs found by `2026-12-26-rtx-3070-ti-logic-cycle-breakdown` are gone or not, and the physics is the same or not.

## Setup

- Before: the engine of `bc25d498`. After: the index element → sector in `OctreeSector`, and `Scene::m_physicsPairSides` in the pairs of `resolveCollisions()`.
- 10 000 balls: `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, CEF disabled, no layer. Three launches of each version, alternated, 125 cycles;
  one launch of the new version up to the cycle 1007. Mean of the `logicsTask : N ms` lines over the same cycles.
- Other scenes: CPU time of the logic thread over 8 s, from 9 s after the load (`/proc/<pid>/task/<tid>/schedstat`), divided by 60 cycles per second. The engine only
  logs a cycle that is over its budget.
- Physics: `tools/physics-bench.py` of projet-alpha, 30 s of simulation, one launch of each, one AFTER the other.
  ⚠️ A first comparison with the two instances side by side proved nothing: they started their recording in the same second, both wrote
  `physics-recording-<second>.json` in the captures folder, and the two results were one file. Compare the `recordingFile` of the two results.
- Octree alone: one program compiled on the old and on the new header, 4 seeds × 12 000 random operations.

## Results

10 000 balls, mean length of a cycle in ms:

| Cycles | Before | After | Medians |
|---|---|---|---|
| 11 to 40 | 162.9, 165.9, 152.3 | 29.6, 26.6, 27.4 | -83 % |
| 41 to 80 | 165.5, 168.3, 157.2 | 26.4, 26.8, 28.4 | -84 % |
| 81 to 120 | 200.3, 201.8, 189.4 | 53.8, 53.8, 53.7 | -73 % |

| Cycles | Before (the run of the breakdown) | After |
|---|---|---|
| 200 to 240 | 340.6 | 69.7 |
| 300 to 340 | 655.1 | 93.7 |
| 500 to 540 | 710.6 | 69.7 |
| 700 to 740 | 781.6 | 82.1 |
| 895 to 935 | 883.5 | 108.1 |

The other scenes, CPU of the logic thread in ms per cycle:

| Scene | Before | After |
|---|---|---|
| `balls-of-steel`, 1000 balls | 5.62 | 2.83 |
| `game-logic` | 1.32, 1.26 | 0.56, 0.61 |
| `city` | 0.45 | 0.45 |
| `citadel` | 0.55 | 0.56 |

What is left at the cycle 880 and after (7 s of `perf`, 7040 samples of the logic thread; the cycles 895 to 935 of that launch last 112.0 ms):

| Part | Share |
|---|---|
| `Node::onCollision()` and the notifications it raises | 39.0 % |
| of which the walk of the siblings in `Node::onUnhandledNotification()` | 38.8 % |
| the pairs (`OctreeSector::forEachSector()` and what it calls) | 21.7 % |
| the ground (`visitTriangles()`, contacts and continuous collision) | 5.7 % |
| the solver | 4.6 % |
| the re-filing (`checkEntityLocationInPhysicsOctree()`) | 1.8 % |

Physics: the two files of samples are the same to the byte, the name of the recording aside (48.9 MB, 58 stations × 1800 cycles); 348 quantities compared, 0 differs.

Octree alone: every element in the same sector in both versions at each of the 1757 checks of each seed; ASan and UBSan 0 report.

Scenes: nine scenes with the layer loaded, exit 0, 0 `VUID-`. AddressSanitizer (`game-logic` then `collision-debug`, `balls-of-steel` then `citadel`): 0 error; the 4 blocks
(about 2.3 KB) libdbus leaks are there in every earlier run too. ThreadSanitizer (`game-logic` with explosions): 0 report.

After these durations two tests of a pair were moved to helper functions (no change of behaviour). The physics, five of the nine scenes, the octree alone and both
sanitizers were run again on that final code, with the same results; its cycles were read once, beside another instance: 28.7, 69.3 and 75.5 ms for the cycles
10 to 40, 120 to 160 and 200 to 240.

## Observations

- The part the breakdown could not name (18 to 44 ms per cycle) is the notification of the impacts: each one makes the root node walk its 10 000 children.
  Item `node-notification-walks-every-sibling`. It is now the first cost of the cycle.
- `game-logic`, an ordinary scene, loses half of its logic cycle: its pairs were 1.1 ms of it.
- `city` and `citadel` have no awake body: nothing to gain, nothing lost.
- With 10 000 balls the simulation is still over its budget (16.7 ms): about 35 cycles per second during the fall, 9 near the cycle 900.

## References

- Items `physics-pairs-against-the-straddlers`, `node-notification-walks-every-sibling`.
- `docs/subsystems/scenes/24-octree-storage-and-traversal-scenes-octreesector-hpp.md`, `docs/subsystems/physics/02-physics-specific-rules.md` (step 2).
