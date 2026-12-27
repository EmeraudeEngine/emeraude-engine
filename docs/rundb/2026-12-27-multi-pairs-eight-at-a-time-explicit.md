---
id: 2026-12-27-multi-pairs-eight-at-a-time-explicit
title: The pairs of the physics step tested eight at a time with explicit instructions, on arm64 and with MSVC
date: 2026-12-27
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory (one thread used, no GPU involved)"
    os: "macOS 27.3"
    driver: "none: a CPU program; Apple clang 21.0.0 (clang-2100.5.3.3), -O2"
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB (one thread used, no GPU involved)"
    os: "Windows 11"
    driver: "none: a CPU program; MSVC 14.44, /O2 /fp:precise"
build: Release flags, a program outside the engine
heads:
  emeraude-engine: Physics/BoxColumns.hpp of the change, not published at the time of the run (boxes recorded with develop@4f5b3625)
  emeraude-base: develop@1026c92 with Math/SIMD.hpp of the change, not published at the time of the run
idle: true (Apple M6 98 % idle; i7 2.1 to 3.1 % of CPU load before each run)
supersedes: [2026-12-27-multi-broad-phase-trial-compilers]
tags: [macos, windows, arm64, neon, performance, cpu, physics, broad-phase, simd]
---

# The pairs of the physics step tested eight at a time with explicit instructions, on arm64 and with MSVC

## Goal

The plain loop of eight comparisons gained 2.5 times only with MSVC, which did not vectorize it. Whether `Physics::BoxColumns` over `Base::Math::SIMD::Float8` gains there
what it gains elsewhere, and whether the NEON version, executed here for the first time, gives the right answers.

## Setup

- The program and the recorded boxes of `2026-12-27-i9-14900k-broad-phase-trial`, with the class of the engine. Three runs.
- `Float8` against the plain version and the operator `>`: 200 000 rounds of eight lanes drawn among zeros of both signs, NaN, infinities, the smallest floats.
- `BoxColumns` against the plain comparison: 44 207 comparisons, empty, infinite and NaN boxes included.

## Results

Today's pairs, one by one, then `BoxColumns`, in ms (three runs):

| Boxes | Apple M6 | i7-13850HX, MSVC |
|---|---|---|
| step 30, 10 000 balls | 6.46, 6.48, 6.48 → 0.41, 0.43, 0.41 | 7.10, 7.01, 6.50 → 0.66, 0.69, 0.61 |
| step 330 | 11.12, 11.13, 11.13 → 0.63, 0.63, 0.63 | 13.80, 14.16, 11.76 → 0.95, 0.95, 0.99 |
| step 600 | 14.03, 13.33, 13.32 → 0.73, 0.74, 0.73 | 16.35, 15.98, 15.29 → 1.09, 0.94, 1.12 |
| step 900 | 30.80, 30.80, 30.82 → 1.45, 1.45, 1.43 | 37.72, 36.80, 35.17 → 2.09, 2.05, 2.06 |
| `game-logic`, step 330 | 0.012, 0.011, 0.011 → 0.004 | 0.012, 0.011, 0.012 → 0.006 to 0.007 |
| `city`, step 330 | 0.009 → 0.003 | 0.008 → 0.005 to 0.006 |

Same pairs in the same order on every file and every run, on both machines. `Float8`: 0 wrong on both, also under AddressSanitizer and UndefinedBehaviorSanitizer on the
Apple M6. `BoxColumns`: 0 missed, 0 different on both. 0 warning (AppleClang `-Wall -Wextra -Wconversion -Wshadow-all -Wdocumentation` on `SIMD.hpp`; MSVC `/W4` on both headers).

The plain loop at the step 900: 2.29 to 2.30 ms on the Apple M6 in the same runs, 15.1 to 15.5 ms with MSVC in the previous one.

NOT run here: the engine itself.

## Observations

- With explicit instructions the three compilers give the same order of gain: 10 times with GCC on the i9, 21 on the Apple M6, 18 with MSVC on the i7.
- The small scenes no longer lose with MSVC: the plain loop took 0.02 ms where one by one takes 0.01.

## References

- `docs/subsystems/physics/02-physics-specific-rules.md` step 2; emeraude-base source-tree doc 40.
