---
id: 2026-12-30-rtx-3070-ti-axis-of-a-set-angle
title: The axis of an object whose angle is animated, before and after
date: 2026-12-30
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@97e4160b (after: + the working tree of the next lot, not reached by these scenes)
  emeraude-engine: develop@fd8de1b8 (after: + the working tree of the fix)
  emeraude-base: develop@e94e7cb (after: + the working tree of the fix)
idle: false (several instances side by side; every value is read per physics cycle or from a pose, none is a duration)
supersedes: []
tags: [animation, rotation, physics, determinism, precision]
---

# The axis of an object whose angle is animated, before and after

## Goal

A macOS run of the base suite failed on the axis of an object turned by `withAngleAbout()` (`2026-12-30-apple-m6-layered-rays-and-rigid-motion-validation`). How far does the axis go,
in the function alone and in a running scene? Does the fix hold it? Does the physics change?

## Setup

- A probe against the headers of the base (GCC, `-O2 -fno-fast-math -ffp-contract=off`): 64 orientations, axes X, Y and Z, one turn per 600 cycles, each orientation read back from
  the last one, bare or through a `CartesianFrame` as an entity keeps it.
- `./projet-alpha --load-demo animation-debug --demo-options model=turning-parts`, window-less, validation layer loaded: `getNodePhysics()` of the wheel every half second, its
  backward vector against the direction it was built with. Before: a build of the heads above, clang with ASan and UBSan. After: GCC Release.
- `tools/physics-bench.py --duration 30`, 61 stations, cycles 60 to 1860: before twice, after once, compared. `city` at `cells-per-side=8,revenants=0`: a drive recorded with the
  binary of before, replayed twice with it and once with the one of after.

## Results

| Worst of 64 orientations, through a frame | 1 minute | 1 hour | 1 day |
|---|---|---|---|
| Before | 0.75° | 18.4° | not run |
| The conversion of the matrix fixed alone | 0.025° | 1.61° | 25.0° |
| The conversion fixed, the axis kept | within 2e-6 at each of 36 000 cycles (base suite) | | |

Bare, without the frame, before: up to 80.5° in 10 minutes.

| Question | Before | After |
|---|---|---|
| The one step that moved the axis the most, wheel of the demo | 1.94681°, at cycle 300, exactly 180° | 0.000012° |
| A matrix and back, 200 000 angles about that axis | 0.00708° | 0.00001° |
| The wheel in the running scene, 80 readings over 45 s | 3.60° | 0.00000° |
| Physics bench, 61 stations, 1800 common cycles | the reference | 0 station differs, 0 sample |
| Replay of `city`, 513 to 616 common cycles | the same digests | the same digests |

Every launch: 0 `VUID-`.

## Observations

- Two defects, one hiding the other. The conversion of a matrix to a quaternion lost the axis near half a turn: base `docs/caution-points.md`. What was left added up by itself: the
  axis was read on the result of the cycle before.
- The physics does not move although 11 stations spend 9604 station-cycles beyond 120°, where the conversion changed: `SoftStepSolver::Body::orientation` is computed and
  integrated at every substep and read by nothing. The solver writes back the relative rotation (`deltaRotation`).
- The run `2026-12-30-rtx-3070-ti-joint-followers-and-set-angles` gave "its axis off by 0.0006° at most" over 2.04 turns: true of what it read, and no proof for longer.

## References

- Animations doc 02 § Turning a node or a static entity; base source-tree doc 47.
