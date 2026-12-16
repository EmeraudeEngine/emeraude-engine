---
id: 2026-12-16-rtx-3070-ti-render-and-logic-thread-profile
title: Where the rendering and logic threads spend their time with 10000 objects (perf, MDI off and on)
date: 2026-12-16
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9, perf (perf_event_paranoid 1 for the run)"
    driver: "Graphics adapters (operating system): 2 | 'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
build: Release + "-g -fno-omit-frame-pointer" (C and C++), a separate tree
heads:
  projet-alpha: main@6e6cec07
  emeraude-engine: develop@6acb3be7
  emeraude-base: develop@e2597dc
idle: true
supersedes: []
tags: [profile, perf, render-thread, logic-thread, render-lists, octree, mdi, shared-ptr]
---

# Where the rendering and logic threads spend their time with 10000 objects (perf, MDI off and on)

## Goal

Run `2026-12-16-rtx-3070-ti-mdi-performance` found that both threads saturate one core each at 10000 objects:
- the rendering thread costs about 9 ms per frame (5.3 ms on the `ScreenSpace` lane), and multi-draw indirect does not
  reduce it;
- the logic thread runs about 960 ms per second from 5000 resting balls on.

Question: where does that time go?

## Setup

The same scene and launch as that run:
- `balls-of-steel balls=10000,lighting=false`, window-less, no validation layer, VSync off;
- a settings copy with the GPU profiler on;
- 60 s after the load, then the pose (0, 126, 128) looking at the origin.

The binary is Release with frame pointers and debug information (`-g -fno-omit-frame-pointer`), built in its own tree.
During the 10 s window: `perf record -q -F 999 --call-graph fp -t <logic TID>,<rendering TID>`. The two threads are
the two busiest, with consecutive TIDs, logic first (`Core::run()` starts it first). The callers were identified from
the stacks:
- `Core::logicsTask` → `Scene::processLogics`;
- `Core::renderingTask` → `Renderer::renderFrame`.

Then `perf script -F ip,sym` per TID, aggregated by the direct child of a chosen parent: the share of all the thread's
samples whose stack holds that parent → child edge.

Profiles:
- `Auto` lane, MDI off: rendering thread only. A second `perf` on the logic thread, run at the same time, wrote an
  empty file.
- `ScreenSpace` lane, MDI off and MDI on: both threads, one `perf` each run.

About 10000 samples per thread and profile. Frame rate under `perf`: 108 (`Auto`) and 179-180 (`ScreenSpace`),
against 111.5 and 187 without it.

## Results

### Rendering thread

Share of the thread's samples per edge of the call tree:

| | `Auto`, MDI off | `ScreenSpace`, MDI off | `ScreenSpace`, MDI on |
|---|---|---|---|
| `Renderer::renderFrameWithInternal` | 89.6 % | 90.2 % | 93.8 % |
| → `Scene::prepareRender` | 72.6 % | 66.1 % | 65.0 % |
| → → `Scene::populateRenderLists` | 62.5 % | 59.5 % | — |
| → → → its raster gather (`rasterFrom`) | 27.3 % | 44.0 % | — |
| → → → its ray-tracing gather (`traceFrom`) | 17.8 % | — (no RT lane) | — |
| → → `SceneMetaData::rebuild` | 4.8 % | — | — |
| → `Scene::renderOpaque` | 15.0 % | 22.2 % | 28.0 % |
| → → `RenderableInstance::Abstract::render` (per-object draws) | 11.9 % | 17.4 % | — |
| → → `MDI::BatchBuilder::render` | — | — | 28.0 % |
| → → → `BatchBuilder::writeCommands` | — | — | 15.5 % |
| → → → `BatchBuilder::buildSegments` | — | — | 11.9 % |

The rendering thread's samples whose leaf is a `shared_ptr` reference count (`_Sp_counted_base` add / release):
12.2 % (`Auto`), 12.5 % and 12.0 % (`ScreenSpace` off / on). Leaf in `malloc` / `free`: 5.4 %, 3.0 %, 3.0 %.

`buildSegments`' own leaves:
- `shared_ptr` reference counts 3.6 %;
- `resolveProgram()` 2.7 %, `buildProgramCacheKey()` 1.1 %, `indirectDrawProgram()` 0.8 %,
  `resolveRenderingProgram()` 0.6 %. The program of every object is resolved again, though `render()` would do the
  same.

`writeCommands` is 14.7 % self time: a loop over 9950 entries, through pointers into the render list's nodes, then
`renderableInstance()` → `indirectCommand()` (geometry, layer count, index buffer, instance-transforms slot).
`perf annotate` crashed (segmentation fault) on this data, so no per-instruction attribution.

### Logic thread (`ScreenSpace`, MDI off)

| Edge | Share |
|---|---|
| `Core::logicsTask` → `Scene::processLogics` | 98.8 % |
| → `Scene::checkEntityLocationInOctrees` | 69.8 % |
| → → `OctreeSector<AbstractEntity, true>::erase` | 63.9 % |
| → → `OctreeSector<AbstractEntity, false>::erase` | 4.7 % |
| → `Scene::resolveCollisions` | 26.7 % |

`checkEntityLocationInOctrees()` re-files an entity with `OctreeSector::updateOrInsert()`, which is `erase()` then
`insert()`. The `erase()` walks the subtree (`OctreeSector.hpp`, the comment above `updateOrInsert()`), with
`std::unordered_set` lookups at each sector. How many entities are re-filed per cycle was not counted.

## Observations

- **The rendering thread's main cost is rebuilding the render lists at every frame**: 60 to 63 % in
  `populateRenderLists()`. That covers, per entity:
  - the octree walk;
  - the copies of renderable instances (`shared_ptr`, atomic reference counts: about 12 % of the thread on their own);
  - `checkRenderableInstanceForRendering()` / program resolution;
  - `RenderBatch` insertion into `std::multimap` lists (allocations).

  The draw recording itself is 15 to 22 %.
- **The ray-tracing gather costs about as much as the raster one.** On `Auto`, `traceFrom` walks every entity within
  `TLASDistance` (1000 m: all 10000 balls) at every frame, 17.8 % of the thread. That matches the 3.6 ms per frame
  `ScreenSpace` saves in the earlier run.
- **MDI's own per-object work costs more than the per-object draws it replaces**: 27.4 % (`writeCommands` +
  `buildSegments`) against 17.4 % for `render()` in the same scene and lane. That is why the earlier run found no CPU
  gain: the indirect call saves the driver work, and the batch builder spends it again. Two visible causes:
  - every object's program is resolved again in `buildSegments()`;
  - `writeCommands()` reads each object's geometry and layer range, although a batch shares them (only `firstInstance`
    differs per object).
- **The logic thread spends 70 % re-filing entities in the octrees**, mostly the physics octree's `erase()`, with
  10000 balls resting for 60 s. Either many bodies are still reported as moved at every cycle (see item
  `physics-body-pinned-on-the-boundary-never-sleeps`), or the cost per re-file is the walk of the whole subtree, or
  both. Not separated here.
- The `perf` overhead (3 to 4 % of the frame rate) does not change the ranking.

## References

- Run `2026-12-16-rtx-3070-ti-mdi-performance` (the A/B this profile explains).
- Graphics doc 26-17 (multi-draw indirect); `Scene.rendering.cpp` (`populateRenderLists()`),
  `Graphics/MDI/BatchBuilder.cpp`, `Scenes/Scene.entities.cpp` (`checkEntityLocationInOctrees()`),
  `Scenes/OctreeSector.hpp` (`updateOrInsert()`).
- Items: `indirect-draw-batching`, `lit-lists-drawn-per-batch-without-mdi`,
  `physics-body-pinned-on-the-boundary-never-sleeps`, `physics-octree-drops-an-entity-outside-the-boundary`.
