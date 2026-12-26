---
id: physics-pairs-against-the-straddlers
title: The physics step tests millions of pairs for a few thousand contacts when thousands of small bodies move
status: open
priority: unranked
scope: Scenes/Scene.physics.cpp (resolveCollisions(), step 2), Scenes/OctreeSector.hpp
opened: 2026-12-26
tags: [performance, cpu, logic-thread, physics, broad-phase, octree, measured]
needs: [quiet-machine]
---

# The physics step tests millions of pairs for a few thousand contacts

## Why

Run `2026-12-26-rtx-3070-ti-logic-cycle-breakdown`, `balls-of-steel` with 10 000 balls: 1.6 to 6.7 million pairs tested per cycle for 800 to 5100 whose boxes
overlap. A body is held by the deepest sector that contains it ENTIRELY: a small ball on the border of a large sector is held by that sector and meets every body
below it, 96 % of the pairs.

The COST of a pair is solved (2026-12-26, physics docs 02 step 2: the box and the body index of each entity are computed once per step). The pairs went from 258 ms
per cycle to 21.7 % of a cycle of 112 ms, about 24 ms, near the cycle 900 (run `2026-12-26-rtx-3070-ti-physics-octree-index-and-pair-boxes`). Their NUMBER is the same.

Unreal Engine 5 (Chaos) files its bodies in a tree of boxes with a separate structure for the moving ones; Unity (PhysX) sorts the boxes along the axes by default
(Sweep and Prune). Neither pays for a border of a sector, both run on several threads.

## What remains

- [ ] The owner decides. The pairs are the first cost of a cycle (36.7 % of 68 ms, run `2026-12-26-rtx-3070-ti-node-notification-lookup`). Three ways were compared on
  recorded boxes (run `2026-12-27-i9-14900k-broad-phase-trial`), step 900 with 10 000 balls, 18.8 ms today:
  - **the same pairs, tested eight at a time** (recommended): 2.1 ms, the same pairs in the same order, so the physics stays identical;
  - the boxes sorted along one axis, tested eight at a time: 1.5 ms, another order of the contacts (deterministic, but another simulation), and it finds the pair
    below;
  - a loose octree: 11.2 ms.
- [ ] The compiler vectorizes the loop with GCC and clang on x86-64: check it with MSVC and AppleClang.
- [ ] Two bodies less than 0.02 m apart, each contained in its own sector on both sides of a border, are not compared: the contact asked ahead of time comes later (1 pair out
  of 4974 at the step 900). The sorted way finds it; the first way keeps it.
- [ ] Prove: the duration of a cycle past the 900th, and `physics-bench.py --compare` at 0 difference.

## ⚠️ Traps

- The pairs wake the sleeping bodies while they are walked: another order can wake a body one step earlier or later.
- A pair without a solved body is skipped, and a sector without one costs no box: keep it, a city holds thousands of static bodies.
- Measure past the 900th cycle: the first ones are the cheapest.

## References

- Physics docs 02; scenes doc 24 (the pairing contract of `forEachSector()`).
