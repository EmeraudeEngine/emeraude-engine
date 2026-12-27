---
id: 2026-12-27-rtx-3070-ti-images-lost-to-the-shared-cache
title: Why the images per second drop when the logic cycles get shorter - the two threads share the L3 cache
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads (36 MB of L3), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: before = main@3c9886d2; after = main@f9176aa7
  emeraude-engine: before = develop@bc25d498; after = develop@00ca3777
  emeraude-base: before = develop@1026c92; after = develop@097b784
idle: true (the desktop session open, no build, no other instance)
supersedes: []
tags: [performance, cpu, render-thread, logic-thread, cache, memory]
---

# Why the images per second drop when the logic cycles get shorter

## Goal

`balls-of-steel balls=10000,lighting=false` draws fewer images per second since the physics octree index, over the same logic cycles. Find what the
rendering thread pays.

## Setup

- `--window-less --disable-cef`, no layer, no frame limit, no sound device. One launch at a time, before and after alternated.
- Window: logic cycles 41 to 81. The journal writes a cycle only over 16.67 ms: the true numbers were rebuilt from the time stamps, 0 or 1 silent cycle
  per launch, so both versions are compared over the same cycles.
- `perf stat --per-thread`, user mode, performance cores. The counters share the hardware (about half of the time each).
- The proof: the version of before, with three small programs beside it (efficiency cores) that read 3 x 40 million random lines per second in 512 MB each, and
  the same programs in 20 KB as the control. There the engine is held on the performance cores (`taskset -c 0-15`) for every row.

## Results

Free placement of the threads (before: 8 launches, 4 of them without the counters below; after: 4 and 3):

| | before | after |
|---|---|---|
| images per second | 440.7 to 468.6, mean 458.8 | 378.6 to 422.4, mean 403.6 (-12 %) |
| instructions per image, rendering thread | 14.40 and 14.50 M | 14.65, 14.83 and 15.04 M |
| processor cycles per image | 12.18 and 12.67 M | 13.85, 14.58 and 15.01 M |
| of which stalled on a miss of the L3 | 1.05 and 1.72 M | 2.65, 3.65 and 3.89 M |
| lines the logic thread brings from the main memory (one launch each) | 29.8 M/s | 151.6 M/s |

Engine held on the performance cores, two launches each:

| | images per second | rendering thread stalled on a miss of the L3 |
|---|---|---|
| before | 449.2, 442.1 | 11.0, 11.3 % |
| before + programs in 20 KB (control) | 437.6, 437.3 | 9.4, 13.1 % |
| before + programs reading the main memory | 426.4, 401.5 | 16.2, 24.0 % |
| after | 419.4, 424.2 | 19.4, 16.3 % |

Where the lines come from in the version of after (samples of `longest_lat_cache.miss`, one launch, 3 s):
- rendering thread: the `std::multimap` of the `RenderBatch` (insertion, balance) 20 %, the reference counts of the `shared_ptr` 21 %, `SceneMetaData::rebuild()`
  7 %, `malloc` 6 %, `isReadyToRender()` and `isMissingSkinningResources()` 10 %;
- logic thread: `resolveCollisions()` 13 %, `Node::getWorldCoordinates()` 12 to 14 %, the copy of the component lists 10 %, the mutexes of the entities 6 %.

## Observations

- The image does the same work (instructions +3 %); the added processor cycles (+2.1 M per image) are the added stalls (+2.0 M).
- The logic thread runs about five times more cycles per second and moves about five times more memory through the L3 both threads share: it evicts what the
  rendering thread reads again at every image. The programs which only read memory reproduce most of the loss on the version of before.
- A first proof with 4 million lines per second showed nothing: the demand misses alone (`mem_load_retired.l3_miss`) leave out the prefetched lines and the writes, thirty
  times more. A second one let the scheduler move an engine thread to an efficiency core: 258 and 294 images per second, set aside.
- Not measured: the cause on the other two machines. On the i7-13850HX the drop is there over the same true cycles (19 % with the index, 6 % with the pairs eight at a time, run
  `2026-12-27-rtx-3500-ada-pairs-eight-at-a-time`); on the Apple M6 there is none between `81ea1ddd` and `00ca3777`, both after the index.

## References

- Items `render-lists-rebuilt-every-frame-cpu-cost`, `scene-publication-republishes-every-entity-at-every-cycle`.
- Runs `2026-12-26-rtx-3070-ti-physics-octree-index-and-pair-boxes`, `2026-12-27-rtx-3070-ti-pairs-eight-at-a-time`.
