---
id: 2026-12-27-multi-broad-phase-trial-compilers
title: The pairs of the physics step tested eight at a time, with AppleClang and MSVC - the compiler decides
date: 2026-12-27
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory (one thread used, no GPU involved)"
    os: "macOS 27.3.1 (26C91), as read by an earlier run"
    driver: "none: a CPU program; Apple clang 21.0.0 (clang-2100.5.3.3), -O2"
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB (one thread used, no GPU involved)"
    os: "Windows 11"
    driver: "none: a CPU program; MSVC 14.44, /O2 /fp:precise"
build: Release flags, a program outside the engine
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: the boxes recorded with develop@4f5b3625
  emeraude-base: develop@1026c92
idle: true for the Apple M6 (load 1.7); not proven for the i7 (one reading of the CPU came back empty, one said 20 %), three runs agree within 11 % on the lines below
supersedes: []
tags: [macos, windows, performance, cpu, physics, broad-phase, simd]
---

# The pairs of the physics step tested eight at a time, with AppleClang and MSVC

## Goal

Whether "today's pairs, eight at a time" gains with the two other compilers what it gains with GCC (`2026-12-27-i9-14900k-broad-phase-trial`: 18.8 to 2.1 ms). The
loop is plain C++: the vector instructions are the compiler's choice.

## Setup

The same program and the same recorded boxes. Three runs, the first one below, in ms.

## Results

| Machine | Step, balls | Today | Loose octree | Sorted | Sorted, eight at a time | Today's pairs, eight at a time |
|---|---|---|---|---|---|---|
| Apple M6 | 30, 10 000 | 6.72 | 5.57 | 1.32 | 0.45 | 0.58 |
| Apple M6 | 330, 10 000 | 11.51 | 9.32 | 1.34 | 0.42 | 0.94 |
| Apple M6 | 900, 10 000 | 31.87 | 9.25 | 3.33 | 1.18 | 2.19 |
| i7, MSVC | 30, 10 000 | 6.52 | 9.58 | 2.46 | 1.93 | 4.06 |
| i7, MSVC | 330, 10 000 | 14.32 | 16.64 | 2.49 | 1.61 | 6.44 |
| i7, MSVC | 900, 10 000 | 39.25 | 16.87 | 5.99 | 4.50 | 15.33 |

The sets of pairs are the ones of Linux.

MSVC, `/Qvec-report:2`: the loop of the eight tests is NOT vectorized (C5002, reason 1200, a data dependence carried by the loop). `/Ob3`, `/arch:AVX2` and `/fp:fast` do not
change it. clang-cl on the same file: 2.3 and 2.9 ms. Variants of the source, step 900: `#pragma loop(ivdep)` 3.2 to 3.3 ms; the loop in a function whose pointers are
`__restrict` parameters 5.1 to 5.6 ms; local `__restrict` pointers 12.8 to 16.0 ms.

Profile of the logic thread of the engine on the Apple M6 (`balls-of-steel`, 10 000 balls, cycles 880 to 935, `4f5b3625`, 3313 samples): the pairs 51 %, 46 % of the thread
in the lambda of one pair, not inlined, whose frame of 4.9 KB is probed at each call. `resolveCollisions()` itself 19 %, of which 17 % in one loop of the continuous
collision: each fast body walks every obstacle to skip the moving ones.

## Observations

- A loop which looks vectorizable is a wish, not a contract: one compiler out of four refuses it, without a word. It confirms the owner decision not to rely on the
  vectorization of the compiler alone.
- Way "today" costs the Apple M6 1.7 times what it costs the i9: that is why its late cycles are longer.

## References

- Item `physics-pairs-against-the-straddlers`.
