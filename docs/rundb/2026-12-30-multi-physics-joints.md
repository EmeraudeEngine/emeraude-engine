---
id: 2026-12-30-multi-physics-joints
title: The physics joints on macOS and Windows — build, base suite, bench to the bit, four scenes
date: 2026-12-30
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
  - hardware: "Laptop, i7-13850HX 20 cores / 28 threads, 80 GB, RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11 (10.0.26300)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (the reference of the comparison)"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@15dbd83c
  emeraude-engine: develop@8ad709f8
  emeraude-base: develop@dc5d820
idle: not told (every value is read per physics cycle, none is a duration)
supersedes: []
tags: [physics, joints, determinism, windows, macos]
---

# The physics joints on macOS and Windows

## Goal

Do the joints of `Node::join()` build and run on the two other systems, and is their physics the same to the bit as on Linux?

## Setup

- The heads above, unmodified, `projet-alpha.data` main@35623a5; Release; the validation layer inserted and proven in every launch; own folders and ports.
- `tools/physics-bench.py --duration 30`, twice on each system. The script has no switch for the layer nor for the folders: a wrapper given to `--launch` adds them.
- The Linux reference was recorded from the tree of the lot, before it was published.
- The three `series` are compared parsed, never the files: `recordingFile` holds a path, and Windows writes CRLF. Digest: SHA-256 of `json.dumps(series, sort_keys=True, separators=(',', ':'))`.
- `physics-joint-debug scene=doors | chains | trailer | lifts`, `--window-less`, five pictures of each, looked at.

## Results

| | macOS (Apple clang 21.0.0) | Windows (MSVC 14.44.35207) |
|---|---|---|
| Build | 0 error, 0 warning | 0 error, 0 warning |
| Base suite, Release | 3468 ran, 3463 passed, 0 failed, 5 skipped | 3465 ran, 3459 passed, 0 failed, 6 skipped (the same in Debug and ASan, 0 report) |
| Bench | 73 stations, 0 missing, cycles 60 to 1860, 0 value not finite | the same |
| Two launches of the bench | identical to the bit | identical to the bit |
| Digest of the series | `786e8dba196039846793e50feec0893dd077151969b2bb4546992323643506fe` | the same |
| The four scenes | exit 0, 0 `VUID-`, 0 `[Error]` | exit 0, 0 `VUID-`, 0 `[Error]` |

**macOS and Windows are identical to the bit on the 73 stations. Linux is identical to them on 72.** The one that differs is `BenchFlatPlate`, without a joint, in one sample of 1800, the first
one (cycle 60): 3 micrometres lower, still paused there while it had begun to settle on Linux. It falls once its mesh is loaded, and two launches on Linux differ in the same way.

The scenes, by eye: the doors open under the balls and the magenta one leaves its hinge above its load; the chains stay whole and the ball knocks one box of three off its pile at each
period (followed by the console on Windows); the trailer stays hitched all round; the lift carries its crate, a door stops against its obstacle, the plate bears its box.

## Observations

- Not of the joints: on macOS, an object the scene has just put back elsewhere leaves a pale silhouette at its old place. Not seen on Linux in six pictures, which proves nothing. Given to
  the lane of the temporal anti-aliasing.
- Not run: the console commands of the joints (`getPhysicsJoints()`, `setPhysicsJointMotor()`), younger than these heads; the Intel graphics, AMD; the cost of a joint.

## References

- Physics doc 24; the Linux run `2026-12-30-rtx-3070-ti-physics-joints`.
