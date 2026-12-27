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

At every frame, for every entity, `populateRenderLists()` then did all this (the entities are no longer read, see below):
- walks the octree and tests the frustum;
- copies the entity's renderable instances (`shared_ptr`): their atomic reference counts are about 12 % of the thread
  alone;
- runs `checkRenderableInstanceForRendering()` (program resolution, `isMissingSkinningResources()`, …);
- inserts a `RenderBatch` into a `std::multimap` (an allocation per node) — until 2026-12-27, see below;
- on a ray-tracing lane, does it all a second time for the TLAS list (every entity within
  `TLASDistance`, no frustum): 17.8 % of the thread. `ScreenSpace` saves 3.6 ms per frame at 10000 objects.

**Seen on a real scene, 2026-12-25** (the forest of `terrain`, ray-traced lane, i7-13850HX and RTX 3500 Ada Laptop, Windows, run
`2026-12-25-rtx-3500-ada-imposter-lit-after-the-filter-validation`): the rendering thread fills its core and holds the
frame at 50 images per second while the GPU is loaded at 58 to 71 %. Of its 19.3 to 20.3 ms per image,
`populateRenderLists()` takes about 5.5, and `populateShadowCastingRenderList()` 3.2 to 3.8: it searches the
octree and prepares its casters again for each cascade of the sun. Recording the opaque draws takes 6.5 to 7.
(2026-12-26: 15.3 to 16.5 ms per image and 59 to 63 images per second since the static entities are at rest, the thread still full; the
shares were not measured again, run `2026-12-26-rtx-3500-ada-static-entities-at-rest-validation`.)
On the i9-14900K the same scene takes 9.7 to 9.9 ms, 44 % of it for the two functions (run
`2026-12-25-rtx-3070-ti-terrain-render-and-logic-threads`).

**The lists no longer read the entities (2026-12-26, owner's go for each step)**: they select in `Scenes::DrawTable` (scenes doc 30).
- The static entities, in rows kept from one frame to the next. `terrain`: the two functions from 4.39 to 0.81 ms per image (run
  `2026-12-26-rtx-3070-ti-static-draw-table`).
- The nodes, in rows written with each published state. `balls-of-steel balls=10000,lighting=false`: the search and the lists from 3.00
  to 1.16 ms per image, the whole image of the rendering thread from 4.04 to 2.03 ms, 270 to 476 images per second; the GPU is now the
  limit there (run `2026-12-26-rtx-3070-ti-draw-table-of-the-nodes`).

**The lists are contiguous and own nothing (2026-12-27)**: no allocation per batch, no `shared_ptr` copy, one sort (scenes doc 15 § The list itself).
`balls-of-steel balls=10000,lighting=false`: 14.1 to 8.7 million processor cycles of the rendering thread per image, 400 to 496 images per second (run
`2026-12-27-rtx-3070-ti-compact-render-lists`). Its samples afterwards: `SceneMetaData::rebuild()` 10 %, the walk of the table 9 %, `checkRenderableInstanceForRendering()` 9 %,
`isReadyToRender()` 7 %, `isMissingSkinningResources()` 7 %, the reference counts still taken 9 % (most in the check of an instance: the render pass of the target's
framebuffer, returned by value). Tried the same day and withdrawn, no gain outside the noise: that render pass by reference, and the question of the skeleton asked on
the near member first (-3 % of instructions, same processor cycles). A step worth its price must avoid the check itself: a program resolved once.

`SceneMetaData::rebuild()` added 4.8 % in 2026-12-16's measurement. Multi-draw indirect cannot help while this dominates (graphics doc 26-17
§ What it saves).

## What remains

- [ ] In the lists themselves, cheapest first (the state of the art: render proxies updated on change, persistent data in
  contiguous arrays, GPU culling as in Unreal's GPU Scene and Unity's GPU Resident Drawer — this engine has none, a stated gap):
  - a program resolved once per instance and render target, cached until the instance changes (done for the static instances in
    view but outside of their draw range, `DrawTable::PreparedInstances`);
  - one selection of the casters for all the cascades of a sun, instead of one per cascade;
  - a TLAS list that is not re-gathered at every frame for static or resting entities (its selection is cheap now, its
    batches are still built at every frame).
- [ ] Measure each step with the same protocol (alternated launch pairs, rendering-thread CPU per frame, `perf`).

## ⚠️ Traps

- On a GPU-bound scene, the CPU share of the rendering thread does not move when its work shrinks: NVIDIA's driver waits for the GPU
  actively (29 to 63 % of the thread's samples on `terrain`). Measure the time of the functions, or hold the process on slower
  cores (`taskset`) until the processor is the limit.
- The double-buffered render state: the walk reads the PUBLISHED state (`readStateIndex`), never the live logic state
  (the comment at the top of `populateRenderLists()`).
- No lock of an entity is taken while the lists are built, and none may come back: a lock held there stalled macOS for 2 to 11 s.
- The render lists' sort keys (scenes doc 15 § Sort keys) and the state-sorted order MDI relies on (graphics doc 26-17).

## References

- Runs: `2026-12-16-rtx-3070-ti-mdi-performance`, `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`,
  `2026-12-25-rtx-3500-ada-imposter-lit-after-the-filter-validation`.
- Graphics doc 26-17; items `indirect-draw-batching`, `lit-lists-drawn-per-batch-without-mdi`.
