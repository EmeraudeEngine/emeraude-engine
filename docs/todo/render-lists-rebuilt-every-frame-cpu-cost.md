---
id: render-lists-rebuilt-every-frame-cpu-cost
title: The render lists are rebuilt from scratch at every frame — 60 % of the rendering thread at 10000 objects
status: open
priority: low
scope: Scenes/Scene.rendering.cpp (prepareRender, populateRenderLists, insertIntoRenderLists), Scenes/RenderBatch, Scenes/SceneMetaData
opened: 2026-12-16
tags: [performance, cpu, render-thread, render-lists, measured]
---

# The render lists are rebuilt from scratch at every frame — 60 % of the rendering thread at 10000 objects

## Why

Measured 2026-12-16 (runs `2026-12-16-rtx-3070-ti-mdi-performance` and
`2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`):
- Scene: `balls-of-steel balls=10000,lighting=false`, RTX 3070 Ti, Release.
- The rendering thread saturates one core and sets the frame rate: 8.9 ms of CPU per frame on the `Auto` lane
  (111 fps), 5.3 ms on `ScreenSpace` (187 fps). The GPU frame is 2.5 to 3.4 ms.
- `perf`: 60 to 63 % of that thread is `Scene::populateRenderLists()`, against 15 to 22 % for the draw recording.

At every frame, for every entity, `populateRenderLists()`:
- walks the octree and tests the frustum;
- copies the entity's renderable instances (`shared_ptr`): their atomic reference counts are about 12 % of the thread
  alone;
- runs `checkRenderableInstanceForRendering()` (program resolution, `isMissingSkinningResources()`, …);
- inserts a `RenderBatch` into a `std::multimap` (an allocation per node);
- on a ray-tracing lane, does it all a second time for the TLAS list (`traceFrom`, every entity within
  `TLASDistance`, no frustum): 17.8 % of the thread. `ScreenSpace` saves 3.6 ms per frame at 10000 objects.

**Seen on a real scene, 2026-12-25** (the forest of `terrain`, ray-traced lane, i7-13850HX and RTX 3500 Ada Laptop, Windows, run
`2026-12-25-rtx-3500-ada-imposter-lit-after-the-filter-validation`): the rendering thread fills its core and holds the
frame at 50 images per second while the GPU is loaded at 58 to 71 %. Of its 19.3 to 20.3 ms per image,
`populateRenderLists()` takes about 5.5, and `populateShadowCastingRenderList()` 3.2 to 3.8: it searches the
octree and prepares its casters again for each cascade of the sun. Recording the opaque draws takes 6.5 to 7.
On the i9-14900K the same scene takes 9.7 to 9.9 ms, 44 % of it for the two functions (run
`2026-12-25-rtx-3070-ti-terrain-render-and-logic-threads`).

`SceneMetaData::rebuild()` adds 4.8 %. Multi-draw indirect cannot help while this dominates (graphics doc 26-17
§ What it saves).

## What remains

- [ ] Owner decision on the approach. The state of the art is retained render lists or render proxies, updated on
  change instead of rebuilt; persistent per-entity data in contiguous arrays; GPU culling. Candidates, cheapest first:
  - a `RenderBatch` list without per-node allocation (a reserved vector, sorted once);
  - no `shared_ptr` copies in the per-frame walk (raw pointers or references, valid for the frame under the
    published render state);
  - a program resolved once per instance and render target, cached until the instance changes;
  - one selection of the casters for all the cascades of a sun, instead of one per cascade;
  - a TLAS list that is not re-gathered at every frame for static or resting entities;
  - retained lists, only re-filed for the entities that moved or changed.
- [ ] Measure each step with the same protocol (alternated launch pairs, rendering-thread CPU per frame, `perf`).

## ⚠️ Traps

- The double-buffered render state: the walk reads the PUBLISHED state (`readStateIndex`), never the live logic state
  (the comment at the top of `populateRenderLists()`).
- The component lock is held only to copy the instances (macOS stalls of 2-11 s otherwise, the comment above
  `collectRenderableInstances`).
- The render lists' sort keys (scenes doc 15 § Sort keys) and the state-sorted order MDI relies on (graphics doc 26-17).

## References

- Runs: `2026-12-16-rtx-3070-ti-mdi-performance`, `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`,
  `2026-12-25-rtx-3500-ada-imposter-lit-after-the-filter-validation`.
- Graphics doc 26-17; items `indirect-draw-batching`, `lit-lists-drawn-per-batch-without-mdi`.
