---
id: 2026-12-26-rtx-3070-ti-node-notification-lookup
title: A parent node finds the child that notifies it by its name - the logic cycle, the load and the closing before and after
date: 2026-12-26
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release (with frame pointers and debug information for the profile)
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: develop@4f4cfde3, without and with the change (not committed yet at the time of the run)
  emeraude-base: develop@1026c92
idle: true for the durations and the profile (the desktop session open, its applications under 2 % of a core each, no build, no other instance); false for the physics, the scenes and the sanitizers, which read no duration
supersedes: []
tags: [performance, cpu, logic-thread, nodes, observer, load-time]
---

# A parent node finds the child that notifies it by its name

## Goal

The walk of the 10 000 siblings at each notification (`2026-12-26-rtx-3070-ti-physics-octree-index-and-pair-boxes`: the first cost of a late cycle) is gone or not,
and the physics is the same or not.

## Setup

- Before: the engine of `4f4cfde3`. After: `Node::onUnhandledNotification()` looks the emitter up in `m_children` by its name and compares the pointer.
- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, CEF disabled, no layer, one instance at a time. Three launches of each version, alternated, 125
  cycles; one launch of each up to the cycle 940 (two of the new version); two short launches of each, alternated, for the closing. Mean of the `logicsTask : N ms` lines.
- Physics: `tools/physics-bench.py` of projet-alpha, 30 s of simulation, one launch of each, started 6 s apart (the `recordingFile` of the two results differ).
- One unused `#include` was removed from `Node.cpp` after these runs; the cascade was built again, nothing was run again.

## Results

Mean length of a cycle in ms:

| Cycles | Before | After |
|---|---|---|
| 11 to 40 | 27.4, 29.1, 26.5 | 28.8, 26.7, 27.2 |
| 41 to 80 | 28.8, 27.2, 28.2 | 27.3, 27.2, 27.5 |
| 81 to 120 | 57.1, 56.3, 53.9 | 56.4, 56.5, 56.2 |
| 200 to 240 | 70.0 | 69.6, 69.2 |
| 300 to 340 | 93.0 | 79.8, 76.4 |
| 500 to 540 | 69.0 | 64.8, 62.9 |
| 700 to 740 | 84.8 | 63.1, 63.1 |
| 895 to 935 | 108.8 | 69.4, 67.4 |

From the shutdown command to the exit of the process: 1.63, 1.65, 1.62 s before; 0.28, 0.29, 0.32 s after.

From the launch to the 45th cycle and the exit: 8 and 8 s before, 3 and 3 s after (read every second). The closing explains 1.3 s of it, the creation of the balls the
other 3 to 4 s.

Profile of the logic thread after the cycle 880 (7025 samples): no walk of the children any more. The pairs 36.7 % (about 25 ms per cycle), the triangles of the ground
9.5 %, the solver 7.9 %, the publication 3.7 %, the re-filing 2.7 %.

Physics: `diff` of the two files of samples shows one line, the name of the recording; 58 stations × 1800 cycles.

Six scenes with the layer loaded (`game-logic` with an explosion, `citadel`, `city`, `collision-debug`, `labyrinth`, `balls-of-steel`): exit 0, 0 `VUID-`.
AddressSanitizer and ThreadSanitizer (`game-logic` with an explosion, then `collision-debug`): 0 error, 0 report; the 4 blocks (about 2.3 KB) libdbus leaks are there in
every earlier run too.

## Observations

- The first cycles gain nothing: the balls are in the air, and only an impact notifies. A measurement which stops at the cycle 120 sees no difference.
- Creating and destroying a child notifies its parent too, several times per child: loading and closing a scene with many nodes under one parent were quadratic.
- With 10 000 balls the cycle stays over its budget (16.7 ms), about 15 cycles per second near the cycle 900 against 9 before. The pairs are the first cost.

## References

- Item `physics-pairs-against-the-straddlers`; `docs/subsystems/scenes/11-critical-points.md` § *A notification climbs by lookup, never by a walk of the children*.
- Before it: `2026-12-26-rtx-3070-ti-physics-octree-index-and-pair-boxes`, `2026-12-26-rtx-3070-ti-logic-cycle-breakdown`.
