---
id: 2026-12-28-rtx-3070-ti-explosions-reduced-together
title: Several young explosions marched in the reduced pass together, picture and cost, RTX 3070 Ti
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@93640271
  emeraude-engine: develop@ac66b091 ("before"), the same with the change of `VolumetricMedia.cpp` and the one of `2026-12-27-rtx-3070-ti-smoke-out-of-the-mirror`, uncommitted at the time of the run ("after")
  emeraude-base: develop@cde7bc5
idle: true (the timings; the pictures were taken while the machine compiled)
supersedes: []
tags: [explosion, volumetric, cost, overlap]
---

# Several young explosions marched in the reduced pass together

## Goal
What do several explosions gain at their dearest moment when they are reduced together, and is it seen?

## Setup
- **Cost**: the script and the scene of `2026-12-27-rtx-3070-ti-five-overlapping-explosions` (five barrels of 4 m, 6 m apart, at 20 m, `physics-debug`, screen-space lane, 1280 × 720), `Combustion/VolumeCount` 4. Three launches of each side in turn, 30 readings per case.
- **Picture**: the same place, one barrel, then four, all of them volumes; the camera's exposure pinned (f/8, 1/250 s, ISO 100), the explosions held at an age for 1.5 s, the upper 640 lines compared.

## Results
Median of each launch, milliseconds:

| Five explosions | `VolumetricMediaEffect`, before | after | `Frame`, before | after |
|---|---|---|---|---|
| 200 ms | 6.35 / 6.03 / 6.02 | **2.11 / 2.04 / 2.21** | 9.20 / 8.88 / 8.88 | **4.95 / 4.88 / 5.08** |
| 450 ms | 2.48 / 2.51 / 2.58 | 2.62 / 2.54 / 2.53 | 5.03 / 5.03 / 5.11 | 5.20 / 5.07 / 5.09 |
| 1000 ms | 3.04 / 3.17 / 3.09 | 3.25 / 3.14 / 3.21 | 5.52 / 5.69 / 5.58 | 5.74 / 5.63 / 5.74 |

At 200 ms `media/full` goes from 5.96 - 6.29 to 0.28 - 0.29, `media/reduced` from 0.06 to 1.74 - 1.93.

| Levels of 255, mean difference (pixels off by more than 24) | 100 ms | 200 ms | 300 ms | 450 ms | 1000 ms |
|---|---|---|---|---|---|
| Four barrels, before / after | 0.26 (191) | 0.25 (0) | 0.21 (0) | 0.19 (0) | 0.12 (0) |
| Four barrels, two launches of before | 0.12 (0) | 0.13 (0) | 0.16 (0) | 0.12 (0) | 0.14 (0) |
| One barrel, before / after | 0.07 (0) | 0.15 (0) | 0.12 (0) | 0.12 (0) | 0.13 (0) |

Ray-traced lane, four barrels, before / after: 0.21 at 200 ms and 0.19 at 450 ms, no pixel off by more than 24.

A flame among them (`game-logic fire=volume`, the wood fire between the two middle ones of four barrels, by night, f/2, 1/125 s, ISO 400): the same picture before and after to the eye at 200 and 1000 ms, no outline where the flame stands in the smoke. Not
compared by pixel: the flame flickers, and the barrels of the scene are thrown.

Twenty-three launches, exit 0, 0 `[Error]`; the three with the layer loaded (five barrels in the screen-space lane, four in the ray-traced one, the flame), all of after: 0 `VUID-`.

Again on the published base, the reversed depth of the views laid under the change (engine `develop@fea7345e`, projet-alpha `main@4e871bbd`), four barrels, before / after: 0.26 (185), 0.21 (0) and 0.19 (0) at 100, 200 and 450 ms. The cost was not taken again.

## Observations
- From 450 ms on the five were reduced already: nothing changes there. The medians of after are 0.05 to 0.1 ms higher, within what one launch differs from the next.
- With five barrels and four volumes the picture cannot be compared: the one its film stands for changes from a launch to the next (43 000 to 68 000 pixels off, at every age).
- Not run: 1440p, a nearer explosion which stands a reduction of three or more beside small ones.

## References
Graphics doc 50, *Several explosions at once*; item `fire-and-explosion-volumes`; run `2026-12-27-apple-m6-five-overlapping-explosions`, the frame this is for.
