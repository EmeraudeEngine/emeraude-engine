---
id: 2026-12-27-rtx-3500-ada-node-notification-lookup
title: A parent node finds the child that notifies it by its name, on Windows - the logic cycle, the load, the closing and the pictures per second
date: 2026-12-27
kind: ab
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release, MSVC 14.44 (Debug compiled only)
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: before = develop@4f4cfde3; after = develop@4f5b3625; also develop@bc25d498 for the pictures per second
  emeraude-base: develop@1026c92
  projet-alpha.data: main@4972705
idle: true (CPU 0 to 10 % before the launches, 25 % before one of them, whose values agree with the others; four readings came back empty; GPU 0 to 4 %)
supersedes: []
tags: [windows, performance, cpu, logic-thread, nodes, observer, load-time, frame-rate, validation]
---

# A parent node finds the child that notifies it by its name, on Windows

## Goal

Whether the gains measured on Linux (`2026-12-26-rtx-3070-ti-node-notification-lookup`) are there on Windows, and whether the drop of the pictures per second seen on
macOS (`2026-12-26-apple-m6-physics-octree-index-and-pair-boxes`) comes from a different view.

## Setup

- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, no layer, one instance at a time. One launch of each version up to the cycle 935, made about 25
  minutes apart. CEF off for the load and the closing, two launches of each version, alternated.
- Pictures per second: the frame counter read every 0.1 s, interpolated at the two end cycles, no frame limit, three launches of each of three versions, alternated.
- Physics: `tools/physics-bench.py` of projet-alpha, 30 s of simulation, one after the other (the `recordingFile` of the two results differ).

## Results

Mean length of a cycle in ms:

| Cycles | Before | After | |
|---|---|---|---|
| 11 to 40 | 50.5 | 51.1 | |
| 81 to 120 | 93.0 | 93.3 | |
| 300 to 340 | 143.1 | 133.6 | -7 % |
| 700 to 740 | 129.2 | 118.1 | -9 % |
| 895 to 935 | 161.3 | 128.2 | -21 % |

| | Before | After |
|---|---|---|
| Launch to the 45th cycle, s | 5.78, 5.78 | 4.43, 4.56 |
| Closing, from the command to the exit, s | 1.19, 1.22 | 0.47, 0.48 |

Pictures per second over the cycles 41 to 80:

| Version | Pictures/s | Pictures per cycle | Cycle, ms |
|---|---|---|---|
| `bc25d498` (before the octree index and the pair boxes) | 252.8, 267.0, 263.6 | 68.4, 69.6, 66.6 | 270.2, 260.4, 252.3 |
| `4f4cfde3` | 208.0, 217.1, 213.6 | 11.4, 11.5, 11.6 | 54.9, 52.8, 54.1 |
| `4f5b3625` | 213.9, 212.9, 214.4 | 11.7, 11.6, 11.5 | 54.9, 54.4, 53.5 |

Over the cycles 895 to 935, one launch: 151.6 pictures/s before, 145.4 after.

Physics: 58 stations, 1800 common cycles, 348 quantities, 0 differs.

Scenes with the layer proven: `game-logic` with three explosions, `collision-debug`, `labyrinth`, then three scenes in one process: 0 `VUID-`, 0 `[Error]`, exit 0.

Build: Release and Debug 0 error, 0 warning. clang-tidy: the one finding kept on purpose. cppcheck 0.

NOT run: a second long launch, `bc25d498` beyond the cycle 125, Debug at runtime, AddressSanitizer, the Intel GPU, the screen-space lane, a windowed launch.

## Observations

- **The pictures per second go down by 19 % over the SAME cycles** once the cycles are five times shorter: a different view does not explain it. The simulation then
  publishes five times more often per second; what it costs the rendering was not looked for. This version (`4f5b3625`) changes nothing to it.
- One long launch of each version: the spread of the late cycles is not known.

## References

- `docs/subsystems/scenes/11-critical-points.md` § *A notification climbs by lookup, never by a walk of the children*.
