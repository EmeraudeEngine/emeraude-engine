---
id: 2026-12-26-rtx-3500-ada-saturated-logic-thread-lock
title: The logic cycle that gives way, on Windows - the worst answer goes from 1.40 to 0.27 s
date: 2026-12-26
kind: ab
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD, not selected)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release (Debug compiled only)
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: after = develop@a7e7ca1c; before = develop@fa4c4439
  emeraude-base: after = develop@bff6350; before = develop@d47426b
  projet-alpha.data: after = main@4972705; before = main@d4ec38c
idle: true (GPU 0 to 4 % before each launch; CPU 2 to 10 %, except one reading at 39 % before "after 7" and one at 16 % before "after 9")
supersedes: []
tags: [validation, scenes, threads, starvation, console, logic-cycle]
---

# The logic cycle that gives way, on Windows

## Goal

Whether the console is kept out by a saturated logic thread on Windows, whose mutexes have another policy again, and whether the logic thread that gives way to
the announced accesses (scenes doc 08) answers there too.

## Setup

- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, no layer: 15 `Camera.getActive()` per launch, 6 launches before and 10 after, one at a time,
  in the order of the table.
- The two versions also differ by the sparks of the explosions and by a ray fix of emeraude-base: neither is in this scene.
- `VK_LAYER_KHRONOS_validation` proven loaded: `game-logic`, 3 `spawn-explosion`, `Stage.loadDemo("city")`, a pause and its end.

## Results

Builds: Release and Debug, 0 error, 0 warning.

Every command answered, every exit 0, 0 `[Error]`.

| Launch | Median answer, ms | Worst answer, ms | Shutdown to exit, s | Logic cycle, median ms |
|---|---|---|---|---|
| before 1 | 181 | 1299 | 2.1 | 286 |
| after 1 | 164 | 269 | 1.6 | 294 |
| after 2 | 164 | 177 | 1.8 | 298 |
| before 2 | 152 | 1233 | 1.9 | 276 |
| after 3 | 149 | 193 | 1.4 | 277 |
| after 4 | 144 | 152 | 1.4 | 274 |
| before 3 | 149 | 459 | 1.7 | 277 |
| after 5 | 140 | 154 | 1.4 | 267 |
| before 4 | 161 | 1261 | 1.5 | 282 |
| after 6 | 163 | 248 | 1.5 | 291 |
| after 7 | 137 | 178 | 1.6 | 264 |
| before 5 | 139 | 1403 | 1.4 | 260 |
| after 8 | 151 | 160 | 1.4 | 281 |
| before 6 | 256 | 1204 | 2.0 | 277 |
| after 9 | 153 | 165 | 1.4 | 284 |
| after 10 | 157 | 162 | 1.5 | 286 |

Worst answer: 459 to 1403 ms before, 152 to 269 ms after; the two ranges do not overlap. Stuck: 0 of 6 before, 0 of 10 after.

Scenes under the validation layer: exit 0, 0 `VUID-`, 0 `[Error]`, 0 "contract violation", 0 overwritten frame. `Camera.getActive()` answers in 15 ms during the pause and
8 ms after it.

## Observations

- The application never stayed stuck on Windows, before or after. But one command per launch waited for two to five cycles before; after, no answer takes longer than a cycle.
- The length of a cycle does not change (260 to 286 ms before, 264 to 298 after). It is the median of the `logicsTask` lines the application wrote, the loading included.
- Not run: the Intel UHD, the screen-space lane, a window, the 10 000 lit balls.

## References

- The same check on Linux and macOS: `2026-12-26-rtx-3070-ti-saturated-logic-thread-lock.md`, `2026-12-26-apple-m6-saturated-logic-thread-lock.md`.
