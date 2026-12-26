---
id: 2026-12-26-rtx-3070-ti-static-entities-at-rest-again
title: The static entities at rest, measured again against the right version of before
date: 2026-12-26
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@46adbd9f
  emeraude-engine: after = develop@b5b12a2e; before = develop@3eba8e3f
  emeraude-base: develop@aa9b811
idle: true (no build and no other test instance; nothing above 12 % of a core as each launch started; the desktop session was open)
supersedes: [2026-12-25-rtx-3070-ti-static-entities-at-rest]
tags: [scenes, logic-thread, performance]
---

# The static entities at rest, measured again against the right version of before

## Goal

Correct the A/B and the pictures of `2026-12-25-rtx-3070-ti-static-entities-at-rest`. That run says its version of before, 0c012167, has the same sources as 3eba8e3f: **false**. 4cea5a80 lies between
them (the volumetric flame, the temporal anti-aliasing, the post-process stack). Its windows also started about 17 s after the launch, inside a period when the long GPU passes are stretched once per launch
(10 to 17 s after the start, for up to 3 s, seen on another scene the same night). Its functional and ThreadSanitizer parts are not concerned.

## Setup

- `terrain`, `day-duration=100000,start-phase=25`, ray-traced lane, `--window-less` 1280×720, no validation layer, camera still at 460 m, perceptual quality factor held at 1.
- Six launches per version, alternated, the order reversed in the fifth pair. Three windows of 6 s per launch, the first one 40 s after the launch.
- CPU: user and system time of each thread over the window. Cycles over budget: the warnings of `Core::logicsTask()` in the window.
- Pictures: `sponza`, `labyrinth`, six pictures per version, 32 s after the camera is there, automatic exposure.

## Results

| Launch | Logic thread, % of a core | Cycles over budget in 6 s | Rendering thread | Images/s |
|---|---|---|---|---|
| before 1 | 98.2, 95.9, 95.2 | 53, 15, 12 | 67.8, 67.9, 67.6 | 64.3, 70.8, 70.8 |
| after 1 | 1.3, 1.3, 1.3 | 0, 0, 0 | 63.6, 63.6, 63.2 | 65.4, 65.4, 62.9 |
| before 2 | 98.8, 97.7, 97.2 | 50, 32, 25 | 67.4, 69.2, 68.6 | 64.6, 70.6, 70.6 |
| after 2 | 1.3, 1.3, 1.3 | 0, 0, 0 | 63.4, 63.2, 63.4 | 63.9, 69.4, 69.4 |
| before 3 | 97.9, 97.3, 97.5 | 17, 17, 16 | 66.4, 68.3, 68.7 | 63.9, 70.1, 70.2 |
| after 3 | 1.3, 1.3, 1.5 | 0, 0, 0 | 63.2, 63.5, 63.3 | 64.2, 70.0, 70.1 |
| before 4 | 96.6, 96.4, 97.7 | 13, 6, 50 | 67.7, 69.4, 70.4 | 64.9, 71.1, 70.9 |
| after 4 | 1.5, 1.5, 1.3 | 0, 0, 0 | 63.4, 63.3, 63.5 | 65.4, 70.6, 70.6 |
| after 5 | 1.5, 1.3, 1.5 | 0, 0, 0 | 63.4, 64.0, 64.1 | 65.4, 71.9, 71.9 |
| before 5 | 96.4, 96.1, 96.6 | 16, 11, 28 | 67.4, 68.2, 68.3 | 64.8, 70.2, 70.1 |
| before 6 | 98.5, 96.9, 96.6 | 117, 25, 25 | 66.6, 65.3, 64.5 | 64.7, 64.8, 62.5 |
| after 6 | 1.3, 1.3, 1.5 | 0, 0, 0 | 63.3, 63.4, 63.9 | 63.9, 69.7, 69.9 |

Images per second, median of the second and third windows: 70.4 before, 69.95 after.

GPU, read at the end of each window of pairs 4 to 6: 1935 to 1950 MHz, P0, 100 % busy in every window, 277 to 287 W, except `before 6`: 267 to 268 W.

Pictures, mean difference per channel on 255, closest pair and median of the pairs:

| Scene | before / before | after / after | after / before |
|---|---|---|---|
| `sponza` | 0.725, 0.850 | 0.701, 1.004 | 0.606, 0.906 |
| `labyrinth` | 0.094, 0.151 | 0.077, 0.168 | 0.065, 0.160 |

## Observations

- The gain on the logic thread holds: 95 to 99 % of a core before, 1.3 to 1.5 % after, no cycle over its budget.
- The images per second do not move: the GPU is full at this pose.
- **One launch in six is slower by 5 to 8 images per second, with each version** (`after 1`, `before 6`), at the same GPU clocks and with less power drawn. Cause not searched. One launch against one proves
  nothing here.
- The first window is slower in every launch (64 to 65), about 5 s after the camera moved. Cause not searched.
- The rendering thread loses 4 to 5 points, as in the first run. Cause not searched.

## References

- Run corrected: `2026-12-25-rtx-3070-ti-static-entities-at-rest`. Scenes doc 29.
