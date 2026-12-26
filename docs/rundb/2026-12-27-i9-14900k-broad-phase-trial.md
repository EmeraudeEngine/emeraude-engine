---
id: 2026-12-27-i9-14900k-broad-phase-trial
title: Three ways to find the pairs of the physics step, on the recorded boxes of real cycles
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB (one thread used, no GPU involved)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "none: a CPU program; GCC 14 and clang 19, -O2 -march=x86-64, the flags of the engine"
build: Release flags, a program outside the engine
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: develop@4f5b3625 + a temporary recording of the boxes (removed)
  emeraude-base: develop@1026c92
idle: false (another session ran functional checks and an analysis on other cores; three series agree within 7 %)
supersedes: []
tags: [performance, cpu, physics, broad-phase, simd]
---

# Three ways to find the pairs of the physics step

## Goal

Which of the three ways of the item `physics-pairs-against-the-straddlers` to program: a loose octree, the boxes sorted along one axis, or the same pairs tested
several at a time.

## Setup

- The boxes, the creation numbers, the states and the sectors of the octree were recorded at the physics steps 30, 100, 330, 600 and 900 of `balls-of-steel` (10 000 and
  1000 balls), `game-logic` and `city`.
- A program replays each way on the same boxes, with the margin of the engine (0.02 m), and compares the sets of pairs. Median of 21 repetitions.
- "Several at a time": the boxes in six arrays of floats, eight tests in a plain loop the compiler vectorizes (SSE2, no intrinsic). The two ways that change the order
  of the pairs sort their result by creation number, sort included in the time.

## Results

In ms, GCC, the first of the three series:

| Step, balls | Pairs which meet | Today | Loose octree | Sorted | Sorted, eight at a time | Today's pairs, eight at a time |
|---|---|---|---|---|---|---|
| 30, 10 000 | 1228 | 4.06 | 6.62 | 1.72 | 0.71 | 0.65 |
| 330, 10 000 | 763 | 6.42 | 11.33 | 1.71 | 0.70 | 0.95 |
| 600, 10 000 | 295 | 7.66 | 11.13 | 2.00 | 0.78 | 1.10 |
| 900, 10 000 | 4973 | 18.84 | 11.23 | 4.08 | 1.50 | 2.07 |
| 900, 1000 | 17 | 0.11 | 0.83 | 0.05 | 0.02 | 0.02 |

Pairs tested at the step 900: 6 495 557 today, 47 583 with the loose octree, 1 297 171 sorted.

clang 19: today's pairs 30.5 ms at the step 900, eight at a time 2.22 ms, sorted and eight at a time 1.41 ms.

`game-logic` and `city`: 0.014 ms or less every way but the loose octree (0.05 ms in `game-logic`).

Today's pairs, eight at a time, come out in the order of today, in every file. The others give another order.

## Observations

- The number of tests does not decide: the loose octree tests 136 times fewer pairs than today and gains less than half, its walk costs more than the tests.
- **One pair is missed today at the step 900**, by the engine and by its version eight at a time: two bodies 0.0186 m apart, each contained in its own sector, on both
  sides of a border. The margin of 0.02 m asks for that contact ahead of time; the octree never compares two neighbour sectors. The contact is found once a body
  straddles the border. The sorted way and the loose octree find it.
- The time inside the engine is higher (about 25 ms near the cycle 900): it also computes the boxes and looks the bodies up.
- NOT run: MSVC and AppleClang, whose vectorization of the loop is not known.

## References

- Item `physics-pairs-against-the-straddlers`; `2026-12-26-rtx-3070-ti-node-notification-lookup` (the share of the pairs in a cycle).
