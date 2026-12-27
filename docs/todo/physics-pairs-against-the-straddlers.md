---
id: physics-pairs-against-the-straddlers
title: The pairs of the physics step miss two bodies on both sides of a border, and run on one thread
status: open
priority: unranked
scope: Scenes/Scene.physics.cpp (resolveCollisions(), step 2), Scenes/OctreeSector.hpp, Physics/BoxColumns.hpp
opened: 2026-12-26
tags: [performance, cpu, logic-thread, physics, broad-phase, octree, measured]
needs: [quiet-machine]
---

# The pairs of the physics step miss two bodies on both sides of a border, and run on one thread

## Why

Run `2026-12-26-rtx-3070-ti-logic-cycle-breakdown`, `balls-of-steel` with 10 000 balls: 1.6 to 6.7 million pairs tested per cycle for 800 to 5100 whose boxes
overlap. A body is held by the deepest sector that contains it ENTIRELY: a small ball on the border of a large sector is held by that sector and meets every body
below it, 96 % of the pairs.

The COST of a pair is solved (2026-12-26, physics docs 02 step 2: the box and the body index of each entity are computed once per step). The pairs went from 258 ms
per cycle to 21.7 % of a cycle of 112 ms, about 24 ms, near the cycle 900 (run `2026-12-26-rtx-3070-ti-physics-octree-index-and-pair-boxes`). Their NUMBER is the same.

Unreal Engine 5 (Chaos) files its bodies in a tree of boxes with a separate structure for the moving ones; Unity (PhysX) sorts the boxes along the axes by default
(Sweep and Prune). Neither pays for a border of a sector, both run on several threads.

The pairs are tested eight at a time since 2026-12-27 (`Physics::BoxColumns`, physics doc 02 step 2): 12.9 % of a cycle of 40 ms past the 900th, against 36.7 % of 68 ms
(run `2026-12-27-rtx-3070-ti-pairs-eight-at-a-time`). What is below is no longer the first cost of a cycle.

## What remains

- [ ] Two bodies less than 0.02 m apart which do not touch, each contained in its own sector on both sides of a border, are not compared: the contact asked ahead of time
  comes later (1 pair out of 4974 at the step 900). The boxes sorted along one axis find it (run `2026-12-27-i9-14900k-broad-phase-trial`: 1.5 ms, five times fewer
  tests), in another order of the contacts: deterministic, but another simulation. The owner decides.
- [ ] Below Unreal Engine 5 and Unity: the pairs, like the whole step, run on one thread.

## ⚠️ Traps

- The pairs wake the sleeping bodies while they are walked: another order can wake a body one step earlier or later.
- A pair without a solved body is skipped, and a sector without one costs no box: keep it, a city holds thousands of static bodies.
- Measure past the 900th cycle: the first ones are the cheapest.

## References

- Physics docs 02; scenes doc 24 (the pairing contract of `forEachSector()`).
