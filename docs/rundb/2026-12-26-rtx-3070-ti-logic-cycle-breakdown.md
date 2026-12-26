---
id: 2026-12-26-rtx-3070-ti-logic-cycle-breakdown
title: Where a logic cycle goes with 10 000 moving balls - the re-filing in the physics octree and the pairs, over 936 cycles, and five ordinary scenes
date: 2026-12-26
kind: measurement
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release, with frame pointers and debug information
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: develop@e0e1ca33 + a temporary probe (clocks and counters in the logic cycle, not committed)
  emeraude-base: develop@1026c92
idle: true (the desktop session open, no build, no other instance)
supersedes: []
tags: [performance, cpu, logic-thread, octree, physics, broad-phase]
---

# Where a logic cycle goes with 10 000 moving balls

## Goal

First step of the item `octree-refiling-saturates-the-logic-thread`: how many bodies are re-filed per cycle, why, how many of them really change of sector, and
what the rest of the cycle costs.

## Setup

- `--window-less`, CEF disabled, no layer, one instance at a time. The probe reads the clock at each step of `Scene::processLogics()` and `Scene::resolveCollisions()`
  and at each re-file, and counts sectors, pairs and boxes; the publication is included in the total.
- `balls-of-steel` with `balls=10000,lighting=false`, 563 s: 936 cycles. The balls fall from the top of the world box, meet the relief of the ground and roll.
- `balls-of-steel` with 1000 balls, `city`, `citadel`, `game-logic`, `collision-debug`: about 400 cycles each, the options of each demo left at their defaults.
- `perf record --call-graph fp`, 6 s during the fall: 8830 samples in the logic cycle.

## Results

10 000 balls, means in ms per cycle:

| Cycles | Whole cycle | Re-filing | Pairs | Continuous collision | Everything else |
|---|---|---|---|---|---|
| 10 to 40 | 159.3 | 77.6 | 60.5 | 1.3 | 19.9 |
| 120 to 160 | 235.1 | 104.5 | 72.4 | 37.6 | 20.6 |
| 200 to 240 | 340.6 | 181.2 | 98.5 | 38.1 | 22.8 |
| 300 to 340 | 655.1 | 413.8 | 162.2 | 38.9 | 40.2 |
| 500 to 540 | 710.6 | 538.2 | 113.9 | 28.6 | 29.9 |
| 700 to 740 | 781.6 | 551.4 | 162.6 | 22.7 | 44.9 |
| 895 to 935 | 883.5 | 540.3 | 258.1 | 14.0 | 71.1 |

The re-filing:

| Cycles | Re-filed | In the same sector after | Sectors visited per re-file | Sectors of the octree | `erase()` | `insert()` |
|---|---|---|---|---|---|---|
| 10 to 40 | 10 000 | 9949 | 1045 | 2281 | 74.7 ms | 1.5 ms |
| 300 to 340 | 10 002 | 8481 | 7166 | 12 897 | 409.3 ms | 2.6 ms |
| 700 to 740 | 9994 | 9191 | 8975 | 13 433 | 546.7 ms | 2.9 ms |
| 895 to 935 | 9994 | 9397 | 9573 | 13 585 | 535.5 ms | 2.9 ms |

Every re-file comes from the physics step (`m_physicsMovedEntities`); none from the walk of the nodes. Each body is re-filed once per cycle.

The pairs:

| Cycles | Tested | Boxes that overlap | Manifolds |
|---|---|---|---|
| 10 to 40 | 1 633 744 | 1225 | 666 |
| 300 to 340 | 4 237 156 | 787 | 743 |
| 700 to 740 | 4 349 782 | 1220 | 1117 |
| 895 to 935 | 6 701 195 | 5146 | 3904 |

About 96 % of them are a body against one held by an ANCESTOR sector. Bodies owned per level of the octree, from the root, near the end: 602, 160, 500, 750, 2327,
4947, 708, 7; 2296 sectors out of 13 585 hold something.

The profile during the fall, share of the logic cycle: `OctreeSector::erase()` 48.8 %; `resolveCollisions()` 46.4 %, of which 21.9 % of the cycle in
`Node::getWorldCoordinates()`, 5.9 % in the hash map of the body indices, 3.4 % in `getAABB()`; the solver 0.5 %.

The other scenes, ms per cycle:

| Scene | Whole cycle | Re-filing | Pairs | Awake bodies |
|---|---|---|---|---|
| `balls-of-steel`, 1000 balls, cycles 300 to 390 | 5.53 | 1.32 | 1.27 | 1000 |
| `game-logic`, cycles 250 to 390 | 1.97 | 0.13 | 1.11 | 150 |
| `collision-debug`, cycles 250 to 390 | 0.80 | 0.03 | 0.20 | 20 |
| `citadel`, cycles 250 to 390 | 0.55 | 0.00 | 0.01 | 0 |
| `city`, cycles 250 to 390 | 0.45 | 0.00 | 0.02 | 0 |

## Observations

- The cycle gets 5.5 times LONGER as the simulation goes on: 6 cycles per second during the fall, about 1.1 near the end. The octree splits where the balls pass and
  never merges (the scene does not enable the automatic collapse), so `erase()` has more and more empty sectors to walk. Every earlier measurement of this scene
  stopped before cycle 160 and saw only the beginning.
- 85 to 99 % of the re-files put the body back where it was.
- The pairs are the second cost, not known until now: a small ball that straddles the border of a large sector is held by that sector, and meets every body below it.
  The box of both bodies is computed again at each pair.
- Part of "everything else" is in no step the probe timed: 1.2 ms per cycle during the fall, 18 between the cycles 300 and 340, 44 near the end. The application's own
  work on its 10 000 actors (their octree is updated there) and what the impacts trigger run in that part; which one it is was not measured.
- After 936 cycles the balls were still awake: the state "10 000 balls resting" of the item was not reached. A sleeping body is not written back by the step, hence
  not re-filed (read in the code).
- When the scene is destroyed, the main thread spends more than 1.4 s in `Node::onUnhandledNotification()`, which walks every child of the root for each notification of
  one of them (seen by chance in a profile that covered the stop).

## References

- Items `octree-refiling-saturates-the-logic-thread`, `physics-pairs-against-the-straddlers`, `node-notification-walks-every-sibling`.
- Earlier runs: `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`, `2026-12-26-rtx-3070-ti-rendering-octree-removed`.
