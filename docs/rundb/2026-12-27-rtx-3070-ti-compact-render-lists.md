---
id: 2026-12-27-rtx-3070-ti-compact-render-lists
title: The render lists in contiguous arrays which own nothing, sorted once, instead of a std::multimap - the rendering thread before and after
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads (36 MB of L3), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@f9176aa7
  emeraude-engine: before = develop@ca76ba5e; after = develop@c295f1a9 (documentation only since) with the change (not committed yet at the time of the run)
  emeraude-base: before = develop@097b784; after = the same with Algorithms/KeyOrder.hpp (not committed yet at the time of the run)
idle: true (the desktop session open, no build, no other instance; a build had ended 20 seconds before the first series)
supersedes: []
tags: [performance, cpu, render-thread, render-lists, cache, memory]
---

# The render lists in contiguous arrays which own nothing, sorted once

## Goal

What the change gives where the rendering thread is the limit and where the graphics card is, and whether the same things are drawn in the same order. It follows
`2026-12-27-rtx-3070-ti-images-lost-to-the-shared-cache`: the `std::multimap` and the reference counts were 41 % of what that thread brings from the main memory.

## Setup

- `--window-less --disable-cef`, no layer, no frame limit, no sound device, one launch at a time, before and after alternated.
- `balls-of-steel balls=10000,lighting=false`: logic cycles 44 to 121 (true numbers, 0 or 1 silent cycle per launch); `perf stat --per-thread` in user mode, performance cores, the
  counters share the hardware.
- `city`, `citadel`: the camera at rest, 5 seconds once the load is over (27 and 30 s). The cycles of the rendering thread are the sum of both sorts of cores, each brought back to
  the time it was really counted.

## Results

`balls-of-steel`, 10 000 balls, three launches each:

| | before | after |
|---|---|---|
| images per second | 406.8, 392.3, 401.2 (mean 400.1) | 499.3, 499.2, 490.8 (mean 496.4, +24 %) |
| processor cycles per image, rendering thread | 14.05, 14.05, 14.24 M | 8.72, 8.92, 8.50 M (-38 %) |
| instructions per image | 15.44, 15.53, 15.47 M | 11.13, 11.19, 11.21 M (-28 %) |
| of which cycles stalled on a miss of the L3 | 2.45, 2.30, 2.58 M | 2.80, 2.97, 2.71 M |

An earlier series of the same change the same night: 400.3, 397.3, 385.0 before, 486.9, 497.7, 490.8 after. The version of `bc25d498`, whose logic cycles are five times longer,
gave 456.9 images per second in one launch with the same counters.

Processor cycles of the rendering thread per image:

| | before | after |
|---|---|---|
| `city` | 11.46, 10.72 M | 9.47, 9.67 M (-14 %) |
| `citadel` (one launch each) | 12.63 M | 11.50 M (-9 %) |

Images per second there, in the launches above: `city` 98.3, 98.4 before and 89.3, 98.0 after, `citadel` 94.1 and 94.2. The 89.3 was checked with eight launches more of `city`,
alternated, four windows of 3 seconds each: 100.1, 98.4, 98.6, 98.3 before (mean 98.9), 99.3, 98.4, 98.8, 98.9 after (mean 98.8). It did not come back, its cause was not found. Inside a
launch the first window gives 93 to 96 and the next two 101 to 103, in both versions.

The order alone (a program apart, GCC 14, one list of keys like the ones of the opaque lists, built and ordered, microseconds):

| keys | `std::multimap` | `std::sort` | `std::stable_sort` | radix by bytes |
|---|---|---|---|---|
| 1 000 | 45 | 8.6 | 9.8 | 8.3 |
| 10 000 | 928 | 403 | 364 | 91 |

The same draws: the statistics of a frame (batches, instances and triangles per level of detail, view and shadows), read 30 times in 9 seconds in each version, take the same single state
on `sponza` and the same two states on `citadel`; read once, they are identical on `light-and-shadow-debug`, `collision-debug` and `reflexion-debug`. The closest pictures, out of 255:

| | before and after | inside a launch, before | inside a launch, after |
|---|---|---|---|
| `sponza` | 0.715 | 0.608 | 0.655 |
| `citadel` | 0.118 | 0.111 | 0.165 |
| `collision-debug` | 0.047 | 0.115 | 0.056 |
| `light-and-shadow-debug` | 0.036 | 0.039 | 0.007 |
| `reflexion-debug` | 0.105 | 3.095 | 4.320 |

`basic-scenery` draws its scenery at random at each launch: the version of before differs from itself as much as from the other one.

Validation layer proven, 0 `VUID-`: `game-logic` with an explosion, `collision-debug`, `labyrinth`, `reflexion-debug`, `light-and-shadow-debug`, `sponza`, `citadel`, `basic-scenery`.
Multi-draw indirect switched on (`Core/Graphics/MDI/Enabled`, off by default), 2 000 unlit balls, the layer proven: 1 indirect call for 797 to 864 draws in both versions, 2 individual
draws, 0 refused, 0 `VUID-`; the same launch under AddressSanitizer, 0 fault.
AddressSanitizer, on scenes that remove things or change (`game-logic` with explosions in four launches, one followed by `collision-debug` and one by `particles`; `particles` then
`labyrinth`, `balls-of-steel` then `reflexion-debug`, `offscreen-rendering` then `animation-debug`): 0 fault, the known leak of libdbus. ThreadSanitizer on `game-logic` with explosions
and `collision-debug`: 0 report. The run with the layer and the pictures of `reflexion-debug` held two small changes more, withdrawn since (below).

## Observations

- The images lost to the shorter logic cycles are more than recovered: the thread still waits as long for the main memory, but it does much less besides.
- On `city` and `citadel` the graphics card sets the pace: the processor works less, the images per second do not move.
- Tried and withdrawn, no gain outside the noise (three launches each: 8.62 M cycles per image against 8.51 M): `Framebuffer::renderPass()` by reference and the near member first in
  `isMissingSkinningResources()`. 3 % fewer instructions, the same time.
- Not measured: `terrain` (its programs were still being generated after 40 seconds), the Apple M6, the i7-13850HX.
- ⚠️ `perf stat` extrapolates the count of each sort of core to the whole time: on a processor with two sorts of cores, adding them counts a thread twice. Multiply each by its share of
  the time first.
- ⚠️ Two instances that take a picture in the same second share the file: three pictures of `sponza` were the same one on both sides, and gave a difference of 0.000. Set aside.
- ⚠️ One reading of the statistics of `citadel` differed between the versions (887 and 879 batches): the scene moves. Compare the sets of states of several readings.

## References

- Scenes doc 15 § The list itself; item `render-lists-rebuilt-every-frame-cpu-cost`; emeraude-base source-tree doc 41.
- Runs `2026-12-27-rtx-3070-ti-images-lost-to-the-shared-cache`, `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`.
