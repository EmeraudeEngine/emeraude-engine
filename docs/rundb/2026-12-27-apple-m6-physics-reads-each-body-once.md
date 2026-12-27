---
id: 2026-12-27-apple-m6-physics-reads-each-body-once
title: The physics step reads each body once per cycle, on macOS - the logic thread, the images, the physics identical to the bit, AddressSanitizer and ThreadSanitizer on the application, Apple M6
date: 2026-12-27
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release
heads:
  projet-alpha: main@5084aa5f
  emeraude-engine: before = develop@f8cb3ec8; after = develop@9466e72e
  emeraude-base: before = develop@7bc5c92; after = develop@c92670f
idle: false (the desktop session open, no build; load average 1.7 to 3.3 before the launches, a terminal up to 15 % of a core)
supersedes: []
tags: [performance, validation, cpu, logic-thread, physics, determinism, macos, asan, tsan]
---

# The physics step reads each body once per cycle, on Apple M6

## Goal

Is the change of `2026-12-27-rtx-3070-ti-physics-reads-each-body-once` correct on macOS, is the physics the same to the bit, what does the logic thread gain, and are images lost with
10 000 balls as on the i9-14900K?

## Setup

- `balls-of-steel balls=N,lighting=false --window-less`, no layer, no frame limit, screen-space lane, three launches of each version, alternated; the engine library loaded by each side
  proven (`lsof`).
- Processor time of the logic thread: `proc_pidinfo`, divided by the scene cycles (`sceneCycle`) really read. The windows are read by polling every 30 ms or so: their bounds are off by 0 to
  3 cycles.
- The balls do not land at the same places from one launch to the next.
- One pair with 10 000 balls is left out: a system analysis process was at 45 % of a core when its second launch began (it read 21.0 and 30.5 ms before, 14.3 and 18.4 after). A fourth pair
  replaces it.

## Results

Processor time of the logic thread per cycle, and images per second, means of three launches:

| balls, scene cycles | before, ms | after, ms | | images per second | cycles per second |
|---|---|---|---|---|---|
| 3 000, 41 to 120 | 4.95 | 4.64 | -6.3 % | 355.5 to 355.4 | 60, 60 |
| 3 000, 200 to 300 | 5.46 | 5.09 | -6.7 % | 296.2 to 297.3 | 60, 60 |
| 3 000, 500 to 600 | 5.37 | 4.91 | -8.5 % | 285.3 to 287.2 | 60, 60 |
| 10 000, 41 to 120 | 20.20 | 13.80 | -31.7 % | 338.5 to 339.7 | 49.0 to 59.9 |
| 10 000, 200 to 300 | 30.02 | 18.37 | -38.8 % | 216.0 to 214.0 | 33.2 to 54.2 |

Each launch, ms per cycle:

| balls, scene cycles | before | after |
|---|---|---|
| 3 000, 41 to 120 | 5.057, 4.784, 5.000 | 4.599, 4.576, 4.737 |
| 3 000, 200 to 300 | 5.473, 5.438, 5.462 | 5.093, 5.088, 5.101 |
| 3 000, 500 to 600 | 5.327, 5.392, 5.389 | 4.926, 4.904, 4.914 |
| 10 000, 41 to 120 | 20.222, 19.902, 20.486 | 13.850, 13.774, 13.783 |
| 10 000, 200 to 300 | 29.936, 29.943, 30.174 | 18.425, 18.319, 18.354 |

Correctness:
- **Identical physics**: `physics-bench`, 58 stations, 1800 common cycles, 0 differing sample, largest gap 0.0.
- Release and Debug: 0 error, 0 warning. Base suite, Release and ASan + UBSan each: 3130 of 3130 ran, 3125 passed, 0 failed, 5 skipped, 0 report.
- The validation layer proven loaded, 0 `VUID-`, 0 `[Error]`, exit 0, journal closed properly: `collision-debug`, `labyrinth`, `game-logic` with three explosions, `balls-of-steel`, and
  `game-logic` then `city` then `balls-of-steel` in one process. Nothing wrong seen on two fixed views per scene.
- 600 of the 3 000 balls against the surface of the relief, 30 s after the load: 0 under it, the lowest centre 0.500 above it (the radius), 571 at rest; before: 0, 0.500 and 567.
- The application under AddressSanitizer (`--disable-cef`, Release), four launches, two of them a chain of four scenes: 0 report, exit 0. Under ThreadSanitizer, three launches
  (`collision-debug`, `balls-of-steel` with 1 000 balls, a chain of four scenes): 0 report, exit 0.
- The gate: clang-tidy, the one finding kept on purpose (`OctreeSector::walkSectors()`); cppcheck 0; include-what-you-use names 5 files, 4 of them with the same lines at the version of
  before. The new one: `test_AlgorithmsKeyOrder.cpp` of emeraude-base, `<ranges>` to remove, where the Linux run asks for it.

Not run: the application in Debug, ThreadSanitizer with 3 000 balls or more, the ray-traced lane (not available here).

## Observations

- With 10 000 balls the gain is larger than on the i9-14900K (-20 and -29 %), and the images do not go down (-0.9 %, against -7 %) while the logic thread does 63 % more cycles per second.
- With 3 000 balls the gain is smaller (-18 to -22 % there). The logic thread rests between two cycles; the kind of core and the clock the system gives it may weigh there, not measured.

## References

- Physics doc 02 § The rows; `2026-12-27-rtx-3070-ti-physics-reads-each-body-once`, `2026-12-27-apple-m6-compact-render-lists`.
