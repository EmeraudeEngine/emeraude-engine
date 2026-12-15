---
id: mdi-batch-cap-drops-draws
title: With MDI enabled, the opaque objects past the 4096th are silently not drawn
status: open
priority: high
scope: Graphics/MDI (BatchBuilder), Scenes/Scene.rendering (Opaque list)
opened: 2026-12-01
tags: [mdi, latent-bug, rendering]
---

# With MDI enabled, the opaque objects past the 4096th are silently not drawn

## Why

Found while writing the frame path plan (`docs/schemas/frame-path.html`, open points), confirmed in the code on
2026-12-01; not yet reproduced at runtime. Latent: multi-draw indirect is OFF by default
(`Core/Graphics/MDI/Enabled`, `DefaultGraphicsMDIEnabled` = false).

`BatchBuilder::buildBatches()` walks the unlit opaque list and stops at its capacity: `if ( totalDrawIndex >=
MaxMDIDraws ) { break; }`, `MaxMDIDraws` = 4096 (`MDI/PerDrawData.hpp`, the size of the per-draw SSBO and of the
indirect buffer). Nothing draws what comes after:

- `BatchBuilder::dispatch()` draws only the batches that were built;
- the loop that follows in `Scene` (`Scene.rendering.cpp`, "Render objects skipped by MDI") redraws only the kinds
  MDI skips ON PURPOSE (sprites, infinity view, adaptive LOD), and only when `skippedCount() > 0` — a count taken
  BEFORE the break, so when every skipped object lies past the cap, they are lost too;
- no warning is traced.

A scene with more than 4096 unlit opaque entries (a city, a forest of non-instanced meshes) would lose the farthest
part of its list, in state-sorted order: whole groups of objects, not the far ones.

## What remains

1. Prove it: a scene past 4096 unlit opaque entries, MDI on, against MDI off (count the draws, look at the image).
2. The owner chooses the fix — options: draw the remainder through the per-object path; flush and refill the buffers
   (several dispatches per frame); size the buffers from the list (growing, by frame in flight). In every case: a
   trace when the cap is reached, and the skipped kinds drawn whatever the position of the break.

## ⚠️ Traps

- The buffers are per frame in flight and written by the CPU while earlier frames may still read them: a growing
  buffer must follow the frames-in-flight rule (`DeferredDestructor`), see graphics doc 06-6 § Slots rewritten while frames are in flight.
- Related, same builder: `mdi-draws-instanced-batches-wrong` (it also takes `geometry(0)`: LOD 0 whatever the
  selected level), `mdi-wrong-texture-after-first-frame`, `lit-lists-drawn-per-batch-without-mdi`.

## References

- `src/Graphics/MDI/BatchBuilder.cpp` — `BatchBuilder::buildBatches()`, `BatchBuilder::dispatch()`.
- `src/Graphics/MDI/PerDrawData.hpp` — `MaxMDIDraws`.
- `src/Scenes/Scene.rendering.cpp` — the opaque pass, the skipped-objects loop.
