---
id: 2026-12-27-rtx-3070-ti-physics-reads-each-body-once
title: The physics step reads each body once per cycle - the logic thread before and after, the physics identical to the bit
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads (36 MB of L3), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: before = main@f9176aa7; after = main@e2059a29
  emeraude-engine: before = develop@9cf1c17a; after = develop@87e7ae92 with the change (not committed yet at the time of the run; what separates the two heads is the fog on the media, no file of the logic thread)
  emeraude-base: before = develop@7bc5c92; after = the same with KeyOrder::keyOf() (not committed yet at the time of the run)
idle: true (the desktop session open, no build, no other instance; graphics card at 0 % just before the series)
supersedes: []
tags: [performance, cpu, logic-thread, physics, cache, determinism]
---

# The physics step reads each body once per cycle

## Goal

What the logic thread gains when `Scene::resolveCollisions()` reads each entity once per step (its frame, its shape, its box, its surface: `Scene::m_physicsBodyRows`), walks the octree once
and visits the ground once per body, instead of asking again at every stage. Is the physics the same to the bit, and does the rendering thread, which shares the last cache, gain images?

## Setup

- `balls-of-steel balls=N,lighting=false --window-less --disable-cef`, no layer, no frame limit, no sound device, one launch at a time, the versions alternated, five launches each.
- The balls fall the same way at every launch: a preloaded library, for the test only, gives `std::random_device` a constant answer.
- Processor time of the logic thread: `/proc/<pid>/task/<tid>/schedstat`, divided by the number of scene cycles of the window. Images: the renderer's counter over the same window.

## Results

Processor time of the logic thread per cycle, medians of five launches (the extremes):

| balls, scene cycles | before, ms | after, ms | |
|---|---|---|---|
| 3 000, 41 to 120 | 6.06 (6.01 - 6.11) | 4.73 (4.52 - 4.85) | -22 % |
| 3 000, 200 to 300 | 8.14 (8.00 - 8.24) | 6.43 (6.38 - 6.60) | -21 % |
| 3 000, 500 to 600 | 8.30 (8.19 - 8.36) | 6.80 (6.75 - 6.88) | -18 % |
| 10 000, 41 to 120 | 30.92 (29.85 - 31.34) | 24.77 (22.77 - 25.87) | -20 % |
| 10 000, 200 to 300 | 44.27 (39.93 - 45.01) | 31.45 (31.28 - 31.93) | -29 % |

An earlier series of five launches, on the change before four small corrections asked by the analysers, gave -22, -22, -19, -21 and -29 %.

Images per second in the same windows: 528, 484 and 467 before, 528, 485 and 469 after with 3 000 balls; with 10 000 balls 504 and 505 over the cycles 41 to 120, 418 (417 to 419) before
and 389 (382 to 393) after over the cycles 200 to 300 (-7 %).

The rendering thread there, per image (cycles 200 to 300, 10 000 balls, two launches each, the version measured with the small change on the nodes below):

| | before | after |
|---|---|---|
| instructions | 19.70, 19.63 M | 19.59, 19.55 M |
| reads served by the main memory | 11.3, 13.3 k | 16.2, 15.0 k |
| cycles stalled on them | 2.66, 3.01 M | 3.44, 3.36 M |

**Identical physics**, before and after:
- `physics-bench`, 58 stations, 1800 cycles: the same recording, value by value.
- `balls-of-steel`, 10 000 balls thrown the same way: 64 of them followed from the cycle 120 to 519, position, orientation, velocities and state, the same values.
- `city`: a drive recorded by the version of before, replayed by the new one, the same digest of every body on the 982 common cycles.

**Tried and not kept**, each measured alone, under the 5 % an optimization needs here:
- a node right under the root answers its world frame without looking at its parent: -2 to -6 % (one window of five above 5 %);
- the components which ignore the moves of their entity are not told about them, and the logic of an entity runs on its list instead of a copy: -2 to -3 %, for 14 headers and a silent fault for
  the component that would forget to say it follows.

## Observations

- With 3 000 balls the logic thread rests between two cycles and the images do not move: it was not what limited them.
- With 10 000 balls it never rests, a cycle is longer than the 16.7 ms it should last. A shorter cycle then means more cycles per second (22 to 32), hence more states published and more of
  the shared cache used: the rendering thread executes the same instructions and waits longer for the memory. The simulation is closer to real time, the images are fewer.

## References

- Physics doc 02 § The rows; scenes doc 24; base source-tree doc 41. `2026-12-27-rtx-3070-ti-pairs-eight-at-a-time`, `2026-12-27-rtx-3070-ti-compact-render-lists`,
  `2026-12-27-rtx-3070-ti-images-lost-to-the-shared-cache`.
