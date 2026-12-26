---
id: physics-pairs-against-the-straddlers
title: The physics step tests millions of pairs for a thousand contacts when thousands of small bodies move
status: open
priority: unranked
scope: Scenes/Scene.physics.cpp (resolveCollisions(), step 2), Scenes/OctreeSector.hpp
opened: 2026-12-26
tags: [performance, cpu, logic-thread, physics, broad-phase, octree, measured]
needs: [quiet-machine]
---

# The physics step tests millions of pairs for a thousand contacts

## Why

Run `2026-12-26-rtx-3070-ti-logic-cycle-breakdown`, `balls-of-steel` with 10 000 balls: 1.6 to 6.7 million pairs tested per cycle for 800 to 5100 whose boxes
overlap, 60 to 258 ms per cycle, against the 16.7 ms a cycle has. With 150 awake bodies (`game-logic`) it is 1.1 ms, more than half of the cycle.

Two causes:
1. **The cost of a pair.** `testPair` looks both bodies up in a hash map, then computes their world frame and their box again: a ball's box is computed hundreds of
   times per cycle.
2. **The number of pairs.** A body is held by the deepest sector that contains it ENTIRELY. A small ball on the border of a large sector is held by that sector and
   meets every body below it: 96 % of the pairs.

Unreal Engine 5 (Chaos) files its bodies in a tree of boxes with a separate structure for the moving ones; Unity (PhysX) sorts the boxes along the axes by default
(Sweep and Prune). Neither pays for a border of a sector, both run on several threads.

## What remains

- [ ] The owner decides, in this order or not:
  - the box of each body computed once per step, in an array the pairs read by index (same pairs, same order: the results cannot change);
  - fewer pairs: a loose octree (a sector holds what is centred in it, up to its size), or the boxes sorted along one axis, as step 4b already does for the fast bodies.
- [ ] Prove: the duration of a cycle past the 900th, and `physics-bench.py --compare` at 0 difference.

## ⚠️ Traps

- The pairs wake the sleeping bodies while they are walked: another order can wake a body one step earlier or later.
- The static pairs are skipped before any lookup (step 2): keep it, a city holds thousands of static bodies.
- Measure past the 900th cycle: the first ones are the cheapest.

## References

- Physics docs 02; scenes doc 24 (the pairing contract of `forEachSector()`).
- Item `octree-refiling-saturates-the-logic-thread`, the first cost of the same cycle.
