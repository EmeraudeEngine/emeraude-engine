---
id: 2026-12-27-rtx-3500-ada-physics-reads-each-body-once
title: The physics step reads each body once per cycle, on Windows - the logic cycle, the images, the physics identical to the bit, AddressSanitizer on the application, RTX 3500 Ada
date: 2026-12-27
kind: ab
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD, not selected)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: before = main@e2059a29; after = main@5084aa5f (documentation only between them)
  emeraude-engine: before = develop@f8cb3ec8; after = develop@9466e72e
  emeraude-base: before = develop@7bc5c92; after = develop@c92670f
idle: true (no build, no other instance; processor 0 to 9 % before the launches, 15 % before the long one of the version of after; graphics card 0 to 4 %)
supersedes: []
tags: [performance, validation, cpu, logic-thread, physics, determinism, windows, msvc, asan]
---

# The physics step reads each body once per cycle, on Windows

## Goal

Is the change of `2026-12-27-rtx-3070-ti-physics-reads-each-body-once` correct with MSVC, is the physics the same to the bit, what does the logic thread gain, and are images lost with
10 000 balls as on the i9-14900K?

## Setup

- `balls-of-steel balls=N,lighting=false --window-less`, no frame limit, no layer, CEF started, the versions alternated.
- 10 000 balls: five launches of each version up to the cycle 305, one long launch of each. The balls are thrown at random. No silent cycle: the scene cycle read at the end equals the
  number of lines of the journal in the 12 launches.
- 3 000 balls: two launches of each, the windows found by `sceneCycle` (most cycles are under 16.67 ms and write nothing).
- Processor time of the logic thread: `GetThreadTimes` (it ticks at 15.6 ms), checked with `QueryThreadCycleTime`.

## Results

10 000 balls, medians of five launches (the extremes):

| scene cycles | before | after | |
|---|---|---|---|
| wall time of a cycle, ms, 11 to 40 | 49.92 (48.79 - 50.66) | 37.68 (37.40 - 38.57) | -25 % |
| 41 to 80 | 51.91 (51.18 - 52.29) | 39.38 (39.16 - 40.58) | -24 % |
| 81 to 120 | 66.59 (66.00 - 67.47) | 47.72 (47.08 - 47.99) | -28 % |
| 200 to 300 | 78.38 (77.52 - 78.41) | 55.44 (54.91 - 56.79) | -29 % |
| processor time of the logic thread, ms per cycle, 41 to 120 | 58.27 (58.05 - 59.64) | 43.44 (42.73 - 43.51) | -25 % |
| 200 to 300 | 77.19 (77.15 - 78.09) | 54.44 (54.22 - 55.23) | -29 % |
| the same in millions of processor cycles, 41 to 120 | 134.5 | 99.7 | -26 % |
| 200 to 300 | 177.7 | 126.2 | -29 % |
| images per second, 41 to 80 | 504.8 (462.7 - 517.4) | 525.3 (427.3 - 526.8) | |
| 41 to 120 | 492.6 (456.7 - 497.2) | 500.8 (420.5 - 509.1) | |
| 200 to 300 | 315.6 (289.7 - 328.7) | 315.0 (261.0 - 319.1) | |

The long launches, ms per cycle, before then after: 87.43 and 62.24 (300 to 340), 79.41 and 56.08 (500 to 540), 79.03 and 59.03 (700 to 740), 83.55 and 63.47 (895 to 935). Images per
second there: 471 and 525 (41 to 120), 312 and 318 (200 to 300), 251.7 and 264.0 (895 to 935).

3 000 balls, 60 logic cycles per second everywhere:

| scene cycles | processor time before, ms per cycle | after | | images per second before | after |
|---|---|---|---|---|---|
| 41 to 120 | 10.56, 10.64 | 9.30, 8.31 | -17 % | 634, 631 | 633, 630 |
| 200 to 300 | 13.38, 14.44 | 12.08, 11.88 | -14 % | 567, 567 | 568, 564 |
| 500 to 600 | 13.94, 15.53 | 13.00, 12.75 | -13 % | 530, 531 | 545, 528 |

In processor cycles: -14, -14 and -13 %.

Correctness:
- **Identical physics**: `physics-bench`, 58 stations, 1800 common cycles, 348 quantities, 0 differs; every raw field of every sample compared cycle by cycle, 1 044 000 values, 0 different.
- MSVC, Release and Debug: 0 error, 0 warning. Base suite, Release and MSVC ASan: 3127 ran, 3121 passed, 6 skipped, 0 failed, 0 report.
- The validation layer proven loaded, 0 `VUID-`, 0 `[Error]`, exit 0, journal closed properly: `game-logic` with three explosions, `collision-debug`, `labyrinth`, `balls-of-steel`, and
  `game-logic` then `city` then `balls-of-steel` in one process; `collision-debug` and `game-logic` in Debug as well, no assertion.
- Every body of `balls-of-steel` read at 15, 45 and 90 s (1 000 balls): 0 value that is not finite, the lowest height stable (-70.32 before, -70.27 after); at 90 s, 1 001 of 1 001 bodies
  slower than 0.05 m/s, 1 000 of them before.
- **AddressSanitizer on the application runs on Windows with `--disable-cef`** (Release, `EMERAUDE_ENABLE_ASAN`, 0 warning): `collision-debug` and `balls-of-steel`, 0 report, exit 0. MSVC has
  no leak detection.
- The gate: clang-tidy, the one finding kept on purpose (`OctreeSector::walkSectors()`); cppcheck 0; hidden names 0.

Not run: AMD, the Intel GPU, the replay of a drive of `city`, the validation layer with 10 000 balls, a close view of a pile.

## Observations

- The gain is the one of the i9-14900K with 10 000 balls (-20 and -29 % there), a little smaller with 3 000 (-18 to -22 % there).
- No image is lost here while the logic thread goes from 12.8 to 18.0 cycles per second over the cycles 200 to 300. ⚠️ The launches of one version differ by more than the 7 % lost on the
  i9-14900K (one of each side was slow in all its windows, the cause not known): no loss was seen, a loss of that size is not excluded.

## References

- Physics doc 02 § The rows; `2026-12-27-rtx-3070-ti-physics-reads-each-body-once`, `2026-12-27-apple-m6-physics-reads-each-body-once`.
