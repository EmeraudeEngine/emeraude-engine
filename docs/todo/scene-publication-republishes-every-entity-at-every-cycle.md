---
id: scene-publication-republishes-every-entity-at-every-cycle
title: The scene publishes every node, and every static entity that holds a light, again at every logic cycle
status: open
priority: unranked
scope: Scenes (Scene::publishStateForRendering(), AbstractEntity::publishStateForRendering(), StaticEntity / Node::onPublishStateForRendering(), the components' publication)
opened: 2026-11-16
tags: [performance, measured]
needs: [quiet-machine]
---

# The scene publishes every node, and every static entity that holds a light, again at every logic cycle

## Why

(As it was before 2026-12-25; what changed is below.) `Scene::publishStateForRendering()` walks every static entity and every node at the end of each logic cycle; each one
copies its coordinates into the render state slot, publishes its render extent and dispatches the publication to its
components (a copy of the component list under the entity's lock) — whether anything changed or not. The code carries
the note itself: "TODO: Check to copy only relevant data to speed up the transfer".

Measured on 2026-11-16 (Release, i9-14900K, a temporary timer around the two entity loops, the mean of 600 cycles,
four launches): the testbed's `terrain`, 13072 static entities that never move, **4.5 to 5.1 ms per logic cycle**
(about 360 ns per entity) — against a logic cycle of 16.7 ms at 60 Hz. `city`, 721 static entities and its nodes: 62 to
79 µs. With the render extent published since that day: 5.1 to 5.5 ms and 70 to 102 µs (an unchanged entity copies its
previous extent; computing it for every entity cost 5.9 to 6.6 ms).

**The other half of the cycle does the same** (2026-12-25): `AbstractEntity::processLogics()` visits every static entity too, whether its
components have something to do or not. On `terrain` the two together fill the logic thread:

- Profile (`perf`, Release, i9-14900K, 13 950 static entities, 79 618 instanced visuals, camera still): the thread is busy 100 % of the time.
  `MultipleVisuals::publishStateForRendering()` 16 %, the copy of the component lists 14 % (their release 5 % more), the mutex of the entities
  15 %, `MultipleVisuals::shouldBeRemoved()` 13 %, the walk of the entity map 7 %, `Scene::publishStateForRendering()` 7 %.
- The cycle sits at the limit of 16.7 ms there: with 73 438 visuals 52 and 86 cycles over it in a run of about 100 s, with 79 618 visuals 682
  and 2396 (median 17 ms).
- On an i7-13850HX (screen-space lane, camera still, 60 s per run, 73 438 visuals) nearly every cycle is over it: 1996 to 2060 of them, median 28.9 to 29.9 ms.
  The logic runs at about 34 cycles per second instead of 60. The same with and without the lot of 2026-12-25.

- ⚠️ **The world runs in slow motion there**, it is not only the thread that is late: past a debt of four cycles `Core::logicsTask()` gives the missed time up. 34 cycles
  per second instead of 60 is a sea, a wind and a physics at 57 % of their speed (read in the code, the cycles counted; run `2026-12-25-rtx-3070-ti-terrain-render-and-logic-threads`).

## What is done (2026-12-25)

The static entities: one with nothing to do is at rest, neither visited nor published until it asks (owner decision: each object signals its
own change; mechanism and contract in scenes doc 29). On `terrain` the logic thread went from 95 to 99 % of a core to 1.3 to 1.5 %, and no cycle
is over its budget any more (run `2026-12-26-rtx-3070-ti-static-entities-at-rest-again`). On an Apple M6, never over its budget, from 77 to 78 % to 1.1 %
(run `2026-12-26-apple-m6-static-entities-at-rest-validation`). On the i7-13850HX the slow motion is gone: from 30 cycles per second to 60, the thread from 98 to
99 % of a core to 2 to 3 % (run `2026-12-26-rtx-3500-ada-static-entities-at-rest-validation`).

## What remains

- **The nodes** are still visited and published at every cycle. `city` holds few of them; no measured scene suffers from it.
- **The lights** keep their entity active, disabled or not (`needsLogics()` true): 548 of the 665 static entities of `labyrinth`, 501 of the
  745 of `city`. Their cost was not measured.

## ⚠️ Traps

- **A slot an entity did not write says "draws nothing"** (2026-11-16): a frame asks
  `AbstractEntity::isPublishedRenderable(readStateIndex)`, the `None` kind of the published extent, and a slot never
  written is `None`. Skipping the publication of an unchanged entity must leave ALL THREE slots holding its state
  first (or copy the previous slot), else the entity vanishes from the frames that latch the slot it skipped.

- The publication is what makes a frame consistent (scenes doc 12): skipping an entity must never leave a slot with a
  state older than the one the logic thread last decided.
- A node's world coordinates depend on its parents: "this node did not move" does not mean its world frame is the same.

## References

- Scenes doc 29: the static entities at rest.
- Scenes doc 12 § *Plain state shared by the logic and rendering threads* (the measurement, with the render extent).
