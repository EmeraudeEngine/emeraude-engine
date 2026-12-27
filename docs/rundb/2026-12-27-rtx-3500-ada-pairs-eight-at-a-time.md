---
id: 2026-12-27-rtx-3500-ada-pairs-eight-at-a-time
title: The pairs of the physics step tested eight at a time and the list of the fixed obstacles, on Windows - the cycles, and the images per second
date: 2026-12-27
kind: ab
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release, MSVC 14.44 (Debug compiled only)
heads:
  projet-alpha: before = main@3c9886d2; after = main@f9176aa7
  emeraude-engine: before = develop@4f5b3625; after = develop@00ca3777; also develop@81ea1ddd for the images per second
  emeraude-base: before = develop@1026c92; after = develop@097b784
  projet-alpha.data: main@4972705
idle: true (CPU 0 to 11 % before the launches, 32 % before one of them, whose values agree with the others; GPU 0 to 2 %; the load before the two physics runs was not read)
supersedes: []
tags: [windows, performance, cpu, logic-thread, physics, simd, frame-rate, validation]
---

# The pairs of the physics step tested eight at a time, on Windows

## Goal

Whether MSVC gets the gains measured on Linux (`2026-12-27-rtx-3070-ti-pairs-eight-at-a-time`), whether the physics is the same to the bit, and what the images per second do.

## Setup

- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, CEF on, no layer, `FrameRateLimit` 0, alternated launches.
- The cycle numbers are true: 0 silent cycle (a cycle under 16.67 ms writes nothing) before the lines 41, 81, 895 and 935. Counting starts at the first line of the journal: a silent
  cycle before it cannot be seen.

## Results

Build: Release and Debug, 0 error, 0 warning. Base suite 3120 tests: 3114 passed, 0 failed, 6 skipped, in Release and under MSVC ASan (0 report). The 14 tests `MathSIMD` pass.
Physics bench: 58 stations, 1799 common cycles at least, 348 quantities, 0 differs.

| launch | 11-40, ms | 41-80, ms | 81-120, ms | images per second at 41-80 (images per cycle) |
|---|---|---|---|---|
| before 1 | 49.6 | 52.0 | 89.9 | 224.3 (11.7) |
| after 1 | 43.1 | 45.8 | 58.2 | 206.3 (9.5) |
| before 2 | 50.3 | 52.0 | 89.6 | 225.8 (11.8) |
| after 2 | 42.6 | 44.6 | 57.6 | 214.0 (9.6) |
| before 3 | 50.0 | 52.6 | 91.0 | 223.2 (11.8) |
| after 3 | 43.0 | 45.8 | 58.6 | 211.3 (9.7) |

One long launch of each, ms:

| | 11-40 | 41-80 | 81-120 | 200-240 | 300-340 | 500-540 | 700-740 | 895-935 |
|---|---|---|---|---|---|---|---|---|
| before | 49.1 | 51.6 | 90.8 | 114.1 | 131.1 | 110.4 | 116.2 | 126.4 |
| after | 44.0 | 46.1 | 59.5 | 67.8 | 77.5 | 69.4 | 68.9 | 73.5 |

Images per second of these two, before then after: 222.1 and 202.0 at 41-80; 150.3 (19.0 per cycle) and 141.5 (10.4) at 895-935.

Three more launches, `81ea1ddd` (the shadow of the smoke, without this change) against `00ca3777`: 227.0, 213.7, 218.5 against 208.9, 199.4, 204.6 images per second.

The journals of the earlier series (`bc25d498`, `4f4cfde3`, `4f5b3625`, three launches each, runs `2026-12-27-rtx-3500-ada-physics-octree-index-and-pair-boxes` and
`2026-12-27-rtx-3500-ada-node-notification-lookup`) hold no silent cycle before the lines 41 and 81: those comparisons were over the same cycles.

Runtime, the validation layer proven in each of the 4 launches: 0 `VUID-`, 0 `[Error]`, exit 0, journal closed properly. Gate: clang-tidy 5 TUs, the one finding kept on purpose;
cppcheck 0; hidden names 0.

## Observations

- A cycle is 42 % shorter at 895-935. The images per second go down by 6 % again, and it is this change, not the shadow of the smoke.
- Over 25 launches of five versions, the period of a cycle at 41-80 follows "A x images in that period + B", with A = 3.7 ms and B = 10.9 ms (rms 2.4 ms): each cycle costs the rendering
  about the same time once, whatever the version, and shorter cycles pay it more often. An arithmetic observation, no profile. It agrees with the cause found on Linux the same day
  (run `2026-12-27-rtx-3070-ti-images-lost-to-the-shared-cache`): the two threads share the L3 cache.
- Not run: Debug at runtime, ASan on the application, a second long launch, the Intel GPU, a windowed launch.

## References

- Physics doc 02; run `2026-12-27-rtx-3070-ti-pairs-eight-at-a-time`.
