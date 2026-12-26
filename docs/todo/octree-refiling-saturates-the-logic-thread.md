---
id: octree-refiling-saturates-the-logic-thread
title: Re-filing bodies in the physics octree takes 70 % of the logic thread with 10000 resting balls
status: open
priority: low
scope: Scenes/Scene.entities.cpp (checkEntityLocationInPhysicsOctree), Scenes/OctreeSector.hpp (updateOrInsert, erase), Scenes/Scene.cpp (processLogics)
opened: 2026-12-16
tags: [performance, cpu, logic-thread, octree, physics, measured]
needs: [quiet-machine]
---

# Re-filing bodies in the physics octree takes 70 % of the logic thread with 10000 resting balls

## Why

Measured 2026-12-16 (runs `2026-12-16-rtx-3070-ti-mdi-performance` and
`2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`):
- Scene: `balls-of-steel lighting=false`, RTX 3070 Ti, Release.
- The logic thread runs 955 to 964 ms per second, one full core, from 5000 balls on, 60 s after the load when the balls
  have landed. 1000 balls: 457 to 501 ms per second.
- `perf` at 10000 balls: 69.8 % of the thread is `Scene::checkEntityLocationInPhysicsOctree()`, 63.9 % in the physics
  octree's `OctreeSector::erase()`. The physics step itself (`resolveCollisions()`) is 26.7 %.

`checkEntityLocationInPhysicsOctree()` re-files through `updateOrInsert()`, which is `erase()` then `insert()`. The `erase()`
walks the subtree, with `std::unordered_set` lookups at each sector. It runs for every node reported as moved, and for
every body the physics step moved (`m_physicsMovedEntities`).

Two causes, not separated yet:
1. too many entities re-filed per cycle: bodies that never slept at the boundary (fixed 2026-12-16), or bodies
   reported as moved by a sub-millimetre jitter, or simply thousands of bodies still falling;
2. a re-file that costs too much: `OctreeSector::update()` exists and searches along the path the current volume would
   take, but `checkEntityLocationInPhysicsOctree()` does not use it.

The logic thread is where the game logic runs: a saturated thread there delays everything else on it.

⚠️ Read on 2026-12-16 (run `2026-12-16-rtx-3070-ti-world-box-walls-sleep`): at 5000 balls the scene runs only 6 to 8
physics cycles per SECOND (1017 cycles 90 s after the load, 2029 to 2390 at 300 s): the "60 s after the load" above is
about 8 s of simulated time, the balls had NOT landed, and a random sample of 64 is still all awake at 300 s. The
saturation is the cost of a cycle while thousands of bodies MOVE, before any sleep can help. Cause 1's "bodies that never
sleep" (the boundary) is fixed by the world box's walls in the solver (2026-12-16): at 1000 balls every ball sleeps by
240 s; at 5000 the logic thread is unchanged (978 against 970 ms per s) because nothing has settled yet.

Profiled again on 2026-12-26 (engine `64e1a160`, `balls-of-steel balls=10000,lighting=false`, 4 s after the load, i9-14900K and
RTX 3070 Ti, Release with frame pointers): `checkEntityLocationInPhysicsOctree()` still takes 56 % of the logic thread, which is at 95 %
of a core. The cost is the search of the OLD sector, not the insertion: `OctreeSector::erase()` walks the whole subtree and asks the
hash set of each sector. In that profile, 2313 samples are in this hash set erase for the physics octree, 295 for the rendering octree.

The rendering octree is gone (2026-12-26, scenes doc 24): 10 to 12 % of a cycle less (run `2026-12-26-rtx-3070-ti-rendering-octree-removed`). What remains here is the physics
octree alone.

Counted on 2026-12-26 (run `2026-12-26-rtx-3070-ti-logic-cycle-breakdown`, 936 cycles with 10 000 balls):
- every moving body is re-filed ONCE per cycle, by the physics step; the walk of the nodes re-files none;
- 85 to 99 % of them go back to the sector they were in;
- a re-file visits 1045 sectors during the fall, 9573 near the end: the octree splits where the balls pass and never merges;
- the re-filing goes from 78 to 550 ms per cycle, the whole cycle from 159 to 883 ms. The insertion alone is 1.5 to 2.9 ms.
- It is the first cost of the cycle, not the only one: the pairs are the second (item `physics-pairs-against-the-straddlers`).

In ordinary scenes (`city`, `citadel`, `game-logic`) the re-filing is 0 to 0.13 ms per cycle.

## What remains

- [ ] The owner decides how the search of the old sector disappears: the octree remembers the sector of each element (an index at its root), as Box2D and PhysX keep
  a handle per body; or `update()`, which searches along the path of the current volume first and walks the whole octree only for a body that changed of sector.
  Computed, not measured: with 600 to 1500 bodies changing of sector per cycle and about 54 microseconds per full walk, `update()` would still cost 30 to 80 ms.
- [ ] What the probe did not name: 18 to 44 ms per cycle outside the steps of the scene (the application's actors, the impacts). Look at it once the two first costs are gone.
- [ ] Prove: the duration of a cycle past the 900th, and the physics results by cycle (`physics-bench.py --compare`, 348 quantities, 0 differs) before and after.

## ⚠️ Traps

- An entity entirely outside the root's bounds is refused by `insert()`; since 2026-12-18
  `checkEntityLocationInPhysicsOctree()` keeps it in `m_physicsOctreeOverflow`, which the physics step gathers
  (`docs/subsystems/physics/06-critical-ground-and-boundary-conventions.md` § An entity put entirely outside the world
  box): a cheaper re-file must keep that answer (the `bool` of `updateOrInsert()`) and the overflow's upkeep.
- `updateOrInsert()`'s comment explains why the former fast path was wrong (the root no longer holds every element).
- `onEntityContentModified()` defers its re-file while the physics step holds the octree lock.

## References

- Runs: `2026-12-16-rtx-3070-ti-mdi-performance`, `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`.
- Items: `ball-against-a-wall-keeps-spinning-and-never-sleeps`.
- The world box's walls as solver contacts (2026-12-16, `docs/subsystems/physics/02-physics-specific-rules.md` step 3b).
