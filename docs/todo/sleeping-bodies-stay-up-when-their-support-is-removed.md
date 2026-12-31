---
id: sleeping-bodies-stay-up-when-their-support-is-removed
title: Bodies asleep on something that is removed stay up in the air
status: open
priority: high
scope: Scenes/Scene.entities.cpp (removal of a node or of a static entity), Scenes/Scene.physics.cpp (islands and sleep)
opened: 2026-12-31
tags: [physics, sleep, defect]
---

# Bodies asleep on something that is removed stay up in the air

## Why

A sleeping body is not solved, and nothing wakes it when what carries it leaves the scene. Seen on 2026-12-31 in `collision-debug` (`projet-alpha`): the five boxes of `BenchStack` asleep,
`destroyNode()` on the lowest one; three seconds later the four others are still at 1.497, 2.495, 3.494 and 4.493 m, asleep, over nothing. Moving the top one by the console brought the
others down.

A crate shot from under a pile, a table taken away, a floor destroyed: the player sees it. Unity (PhysX) wakes what touched a removed actor by default, Box2D as well: below the reference.

## What remains

- Wake the sleeping island of whatever touched the entity that leaves: a node, a static entity, one that stops being solid (`setCollidable(false)`, a withdrawn shape). A body JOINED to it
  already wakes up (physics doc 24).
- The same question for a support that is MOVED by hand (`setPosition()`): not looked at.
- The ragdolls that `RagdollKeeper` freezes lose their bodies: what sleeps on one keeps its place, which is what is wanted there. Decide it, do not let it happen.

## ⚠️ Traps

- A sleeping body has no contact in the step: who touched whom is not known at that moment. The boxes of the octree around the removed shape, grown by the speculative margin, are.
- The removal is announced from any thread, with the physics octree locked: the waking is deferred or made outside the lock (`onEntityContentModified()` shows the way).
- The physics bench removes nothing: it must stay identical.

## References

- Physics doc 02 § islands and sleep; `docs/caution-points.md` § *a removed node stayed an invisible solid*.
