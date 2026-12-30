---
id: 2026-12-30-multi-constraints-between-nodes
title: The constraints between nodes on macOS and Windows — build, four scenes, first MSVC break
date: 2026-12-30
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
  - hardware: "Laptop, i7-13850HX 20 cores / 28 threads, 80 GB, RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11 (10.0.26300)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: temporary branch@ad92a668
  emeraude-engine: temporary branch@0bd7122e
  emeraude-base: temporary branch@c5064f5
idle: false
supersedes: []
tags: [constraints, windows, macos]
---

# The constraints between nodes on macOS and Windows

## Goal

Do the constraints of `Node::constrain()` build and run on the two other systems? Nothing was measured: a look at the pictures.

## Setup

- Detached worktrees of the heads above, `projet-alpha.data` main@35623a5; Release; `--window-less`, the validation layer inserted and proven, own ports and folders.
- `constraint-debug link=turrets | hand-to-hand | camera | gears`, three pictures of each, looked at.
- Windows ran with ONE local change, in `src/Scenes/Constraint/Set.hpp`: copies and moves deleted, destructor defaulted. It is the change published as `e4941075`.

## Results

| | macOS (AppleClang) | Windows (MSVC 14.44) |
|---|---|---|
| Build | 0 error, 0 warning | unpatched: fails, C2280 in `Constraint/Set.cpp` and `Constraint/Solver.cpp`; with the change: 0 error, 0 warning |
| Base suite, Release | 3422 of 3422 ran, 3417 passed, 5 skipped | not run at these heads |
| The four scenes | exit 0, 0 `VUID-`, 0 `[Error]` | exit 0, 0 `VUID-`, 0 `[Error]` |
| Turrets | both aim at the ball | both beams go through the ball |
| Sword | goes through the hands; its place on the back was not caught | held in front, then on the back |
| Camera | the red box near the vehicle in two pictures, close to the viewer in one | the box and the vehicle move round the course |
| Gears | look meshed; the two wheels turn with the steering wheel | gears and steering turn |

Later the same day, on the published heads (base `dc5d820`, engine `8ad709f8`, projet-alpha `15dbd83c`), unpatched, MSVC 14.44.35207: the whole cascade builds, 0 error, 0 warning; the base suite in
Release, Debug and ASan: 3465 ran, 3459 passed, 0 failed, 6 skipped, 0 report.

## Observations

- An exported class that holds what only moves breaks on Windows alone: `docs/windows-export-api.md` § 6 tells how to see it elsewhere.
- Not of the constraints: behind the object the camera follows, the uncovered ground shows a blocky trail on Windows. Still there without the motion blur, not seen without the temporal
  anti-aliasing. Not known whether it is older than these heads.
- Not measured: the contact of the teeth, the lag of the camera, its level horizon. Not run on the Intel graphics of the laptop.

## References

- Scenes doc 32; the Linux run `2026-12-30-rtx-3070-ti-constraints-between-nodes`.
