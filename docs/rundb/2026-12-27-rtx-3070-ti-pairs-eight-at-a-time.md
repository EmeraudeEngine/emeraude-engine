---
id: 2026-12-27-rtx-3070-ti-pairs-eight-at-a-time
title: The pairs of the physics step tested eight at a time, the fixed obstacles of the continuous collision in a list of their own - the logic cycle before and after
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release (with frame pointers and debug information for the profile)
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: before = develop@4f5b3625; after = the same with the change (not committed yet at the time of the run)
  emeraude-base: before = develop@1026c92; after = the same with Math/SIMD.hpp (not committed yet at the time of the run)
idle: true for the durations and the profile (the desktop session open, no build, no other instance; a build had just ended before the pair search alone and the first launches, whose values are those of the later ones); false for the physics, the scenes and the sanitizers, which read no duration
supersedes: []
tags: [performance, cpu, logic-thread, physics, broad-phase, continuous-collision, simd]
---

# The pairs of the physics step tested eight at a time, the fixed obstacles in a list of their own

## Goal

What the two changes give in the engine, and whether the physics stays the same:

1. the boxes of the pairs compared eight at a time (`Physics::BoxColumns` over `Base::Math::SIMD::Float8`), then the exact test on what is kept;
2. the obstacles of the continuous collision that are not dynamic in a list of their own (a profile on the Apple M6 gave 17 % of the logic thread to the walk of all of
   them, run `2026-12-27-multi-broad-phase-trial-compilers`).

## Setup

- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, CEF disabled, no layer, one instance at a time. Three launches of each version, alternated, 125
  cycles; one launch of each version up to the cycle 935. Mean of the `logicsTask : N ms` lines over the same cycles.
- A first form of the change 1 was timed too: the same groups of eight in a plain loop, vectorized by GCC, without the change 2.
- Ordinary scenes: the CPU time of the logic thread over a few seconds, 60 cycles per second.
- The pair search alone: the program of `2026-12-27-i9-14900k-broad-phase-trial` on the recorded boxes, with the class of the engine.

## Results

Cycle in ms, median of three launches:

| Cycles | Before | After | |
|---|---|---|---|
| 11 to 40 | 27.5 (27.5, 27.5, 27.8) | 24.1 (24.2, 24.1, 23.8) | -12 % |
| 41 to 80 | 26.9 (27.2, 26.9, 26.7) | 24.0 (24.2, 24.0, 23.5) | -11 % |
| 81 to 120 | 54.0 (54.0, 55.5, 53.9) | 32.8 (33.5, 32.6, 32.8) | -39 % |

One launch of each:

| Cycles | Before | The plain loop, change 1 alone | After |
|---|---|---|---|
| 120 to 160 | 66.4 | 60.8 | 37.4 |
| 200 to 240 | 69.0 | 62.1 | 38.7 |
| 300 to 340 | 77.0 | 67.0 | 44.5 |
| 500 to 540 | 63.1 | 56.0 | 38.8 |
| 700 to 740 | 63.8 | 52.2 | 38.5 |
| 895 to 935 | 67.9 | 48.0 | 39.7 |

The pair search alone, step 900, 6.5 million pairs, in ms:

| Compiler | One by one | Plain loop | `BoxColumns` with `SIMD::Float8` |
|---|---|---|---|
| GCC | 17.73 | 2.03 | 1.69 |
| clang 19 | 28.95 | 2.18 | 1.55 |

Same pairs in the same order as one by one, on every recorded file tried (`b10k-900`, `b10k-30`, `gl-330`, `city-330`).

Logic thread in ordinary scenes, ms per cycle: `balls-of-steel` with 1000 balls 2.98 before, 2.60 after; `game-logic` 0.574, 0.619, 0.562, 0.627 before, 0.610, 0.539,
0.505, 0.570 after (the same within the noise); `city` 0.544 and 0.528; `citadel` 0.618 and 0.608.

Profile of the logic thread, cycles 880 on (5140 samples over 7 s, the change rebased on `develop@81ea1ddd`): `resolveCollisions()` 73.8 % with what it calls. The walk
of the pairs is 12.9 % of the thread, `BoxColumns::forEachNear()` with the exact tests 6.0 % (36.7 % for the pairs in the run
`2026-12-26-rtx-3070-ti-node-notification-lookup`). No sample on the walk of the fixed obstacles; 0.6 % on the walk of the dynamic ones. Next: the ground 14.3 %, the
solver 13.7 %, the world frames read again (`Node::getWorldCoordinates()`) 6.2 %, the publication 5.5 %, the filing in the octree 4.4 %.

Physics (`tools/physics-bench.py` of projet-alpha, 30 s of simulation, the `recordingFile` of the two results differ): the same file to the byte, 58 stations, 1800 cycles.

Random check of `BoxColumns` against the plain comparison (44 207 comparisons, empty, infinite and NaN boxes included): 0 missed, 0 different, also under
AddressSanitizer and UndefinedBehaviorSanitizer.

`game-logic` with explosions, `citadel`, `city`, `collision-debug`, `labyrinth`, `balls-of-steel` in one process with the layer proven: 0 `VUID-`, exit 0. The same
two physics scenes under AddressSanitizer (the known leak of libdbus only) and ThreadSanitizer (0 report). These checks ran on the change rebased on `develop@81ea1ddd`.

Pictures per second, the versions already published, three launches each: 459, 469, 456 over the cycles 41 to 81 before the octree index and the pair boxes (cycles of
about 165 ms); 413, 427, 422 over the cycles 41 to 121 of `4f5b3625` (about 44 ms). The windows are not the same: it says the direction, not the size.

## Observations

- The two changes add up differently along the run: the walk of the obstacles weighs most when many balls are fast (cycles 81 to 340).
- The explicit instructions are faster than the loop vectorized by the compiler, and do not depend on it.
- The pictures per second go down when the cycles get shorter, here as on Windows (run `2026-12-27-rtx-3500-ada-node-notification-lookup`): the cause is not known.

## References

- `docs/subsystems/physics/02-physics-specific-rules.md` steps 2 and 4b; emeraude-base source-tree doc 40.
