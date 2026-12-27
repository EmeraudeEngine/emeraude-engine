---
id: 2026-12-27-rtx-3500-ada-compact-render-lists
title: The render lists in contiguous arrays which own nothing, on Windows - 2.6 times the images per second with 10 000 moving objects, RTX 3500 Ada
date: 2026-12-27
kind: ab
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD, not selected)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@f9176aa7
  projet-alpha.data: main@4972705
  emeraude-engine: before = develop@ca76ba5e (documentation only up to c295f1a9); after = develop@9cf1c17a; an older reference = develop@4f5b3625
  emeraude-base: before = develop@097b784; after = develop@7bc5c92
idle: true (processor 0 to 20 % and graphics card 0 to 4 % before the launches, no build)
supersedes: []
tags: [performance, validation, cpu, render-thread, render-lists, windows, msvc]
---

# The render lists in contiguous arrays which own nothing, on Windows

## Goal

Is the change of `2026-12-27-rtx-3070-ti-compact-render-lists` correct with MSVC, and are the images lost to the shorter logic cycles recovered?

## Setup

`--window-less`, no layer, no frame limit; CEF on for `balls-of-steel`, off for `city`. The launches in the order they ran, alternated. The numbers of the logic cycles are true (0 silent
cycle before the lines 41, 81, 895 and 935).

## Results

`balls-of-steel balls=10000,lighting=false`, ms per logic cycle, then images per second over the cycles 41 to 80 (per cycle):

| launch | 11-40 | 41-80 | 81-120 | images per second |
|---|---|---|---|---|
| ca76ba5e | 43.4 | 45.0 | 58.0 | 212.4 (9.6) |
| 9cf1c17a | 45.7 | 48.5 | 60.1 | 559.6 (27.2) |
| 4f5b3625 | 50.7 | 53.6 | 91.5 | 214.3 (11.5) |
| ca76ba5e | 42.9 | 45.8 | 58.0 | 214.0 (9.8) |
| 9cf1c17a | 45.6 | 47.6 | 60.3 | 579.6 (27.6) |
| 4f5b3625 | 50.3 | 51.7 | 89.4 | 225.2 (11.7) |
| ca76ba5e | 43.4 | 46.1 | 59.3 | 214.4 (9.9) |
| 9cf1c17a | 46.5 | 48.7 | 62.0 | 559.2 (27.3) |

Medians, before and after: 214.0 to 559.6 images per second (2.6 times); the logic cycles 5, 6 and 4 % longer. The three launches of each side do not overlap in any column.

One long launch of each, ms per logic cycle:

| | 11-40 | 41-80 | 81-120 | 200-240 | 300-340 | 500-540 | 700-740 | 895-935 |
|---|---|---|---|---|---|---|---|---|
| before | 43.5 | 45.6 | 58.9 | 66.8 | 77.4 | 69.6 | 69.4 | 72.2 |
| after | 47.3 | 49.4 | 63.1 | 72.0 | 83.0 | 74.6 | 75.1 | 77.3 |

Images per second there: 210.4 to 561.0 over the cycles 41 to 80, 142.2 to 280.1 over the cycles 895 to 935.

`city`, the camera at rest, three windows of 10 seconds: 116.1, 116.4, 116.1 and 115.8, 115.5, 115.4 before; 115.4, 115.0, 115.0 and 115.4, 115.2, 115.0 after. The graphics card is at
100 % in the four launches.

Correctness:
- MSVC 14.44, Release and Debug: 0 error, 0 warning. Base suite, Release and MSVC ASan: 3126 ran, 3120 passed, 6 skipped, 0 failed, 0 report.
- The validation layer proven in each, 0 `VUID-`, exit 0: `game-logic` with three explosions, `particles`, `collision-debug`, `labyrinth`, `water-world`, `reflexion-debug`, and `game-logic`
  then `city` then `balls-of-steel` in one process; `game-logic` in Debug as well, no assertion. One `[Error]`, in `water-world`, both versions: an ambience without a sound source, with the
  audio disabled by the command line. The pictures are right by eye, with the version of before beside for three of them.
- Multi-draw indirect on (`balls-of-steel`, its default number of balls): 1 indirect call for 504 draws, 2 individual draws, 0 refused, 0 `VUID-`.
- The gate: clang-tidy, the three findings of the ledger; cppcheck 0; hidden names 0.

Not run: the physics bench, a glass, multi-draw indirect with 10 000 balls, the screen-space lane, the Intel UHD, a windowed launch, ASan on the application, a second long launch.

## Observations

- The gain is much larger than on the i9-14900K (+24 %): the `std::multimap` allocated one node per drawn object at every frame. Whether the Windows heap is what made it so slow there was
  not measured.
- The logic cycles are 4 to 7 % longer: the rendering thread now draws 2.6 times more images beside them. The two threads share the last cache; the cause was not measured here.
- On `city` the graphics card is the limit, on this machine as on the two others.

## References

- Scenes doc 15 § The list itself; `2026-12-27-rtx-3070-ti-compact-render-lists`, `2026-12-27-apple-m6-compact-render-lists`.
