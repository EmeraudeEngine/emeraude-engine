---
id: octree-refiling-saturates-the-logic-thread
title: Re-filing entities in the octrees takes 70 % of the logic thread with 10000 resting balls
status: open
priority: unranked
scope: Scenes/Scene.entities.cpp (checkEntityLocationInOctrees), Scenes/OctreeSector.hpp (updateOrInsert, erase), Scenes/Scene.cpp (processLogics)
opened: 2026-12-16
tags: [performance, cpu, logic-thread, octree, physics, measured]
---

# Re-filing entities in the octrees takes 70 % of the logic thread with 10000 resting balls

## Why

Measured 2026-12-16 (runs `2026-12-16-rtx-3070-ti-mdi-performance` and
`2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`):
- Scene: `balls-of-steel lighting=false`, RTX 3070 Ti, Release.
- The logic thread runs 955 to 964 ms per second, one full core, from 5000 balls on, 60 s after the load when the balls
  have landed. 1000 balls: 457 to 501 ms per second.
- `perf` at 10000 balls: 69.8 % of the thread is `Scene::checkEntityLocationInOctrees()`, 63.9 % in the physics
  octree's `OctreeSector::erase()`. The physics step itself (`resolveCollisions()`) is 26.7 %.

`checkEntityLocationInOctrees()` re-files through `updateOrInsert()`, which is `erase()` then `insert()`. The `erase()`
walks the subtree, with `std::unordered_set` lookups at each sector. It runs for every node reported as moved, and for
every body the physics step moved (`m_physicsMovedEntities`).

Two causes, not separated yet:
1. too many entities re-filed per cycle: bodies that never sleep, see `physics-body-pinned-on-the-boundary-never-sleeps`;
   or bodies reported as moved by a sub-millimetre jitter;
2. a re-file that costs too much: `OctreeSector::update()` exists and searches along the path the current volume would
   take, but `checkEntityLocationInOctrees()` does not use it.

The logic thread is where the game logic runs: a saturated thread there delays everything else on it.

## What remains

- [ ] Count, per cycle, the entities re-filed (each octree) and why (moved node, physics-moved body, reshaped), with
  10000 balls resting.
- [ ] Then the owner decides: fewer re-files (sleep, a movement threshold, staying in a sector that still contains the
  body), a cheaper re-file (`update()`, or a direct back pointer from the entity to its sector), or both.
- [ ] Prove: the logic thread's CPU per second and the physics results by cycle (`physics-bench.py --compare`) before
  and after.

## ⚠️ Traps

- An entity entirely outside the root's bounds is dropped by `insert()` (item
  `physics-octree-drops-an-entity-outside-the-boundary`): a cheaper re-file must not widen that hole.
- `updateOrInsert()`'s comment explains why the former fast path was wrong (the root no longer holds every element).
- `onEntityContentModified()` defers its re-file while the physics step holds the octree lock.

## References

- Runs: `2026-12-16-rtx-3070-ti-mdi-performance`, `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`.
- Items: `physics-body-pinned-on-the-boundary-never-sleeps`, `physics-octree-drops-an-entity-outside-the-boundary`.
