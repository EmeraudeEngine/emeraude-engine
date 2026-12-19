---
id: indirect-draw-batching
title: Indirect draw / draw-call batching
status: open
priority: medium
scope: Graphics/Renderer
opened: unknown
tags: [gpu-driven, performance]
needs: [quiet-machine]
---

# Indirect draw / draw-call batching

## Why

Part of the GPU-driven roadmap: use `vkCmdDrawIndexedIndirect` to batch draws by pipeline/material
and cut per-draw CPU overhead.

## What remains

- [ ] Batch by pipeline/material through indirect draws.
- [ ] Cut `MDI::BatchBuilder`'s own per-object cost first. `perf` (run
  `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`, 10000 objects): `writeCommands()` + `buildSegments()` take
  27.4 % of the rendering thread, against 17.4 % for the per-object draws they replace. Two visible causes:
  - `buildSegments()` resolves every object's program again (`indirectDrawProgram()` → `resolveProgram()`);
  - `writeCommands()` reads each object's geometry and layer range, although a batch shares them (only
    `firstInstance` differs).

  Measure with the same protocol (rendering-thread CPU per frame, alternated launch pairs).

## ⚠️ Traps

- Multi-draw indirect already exists for the UNLIT opaque list (**OFF by default**, `Core/Graphics/MDI/Enabled`;
  rebuilt 2026-12-16 on the regular programs, graphics doc 26-17). Measured 2026-12-16 (run `2026-12-16-rtx-3070-ti-mdi-performance`): no CPU gain on the
  rendering thread, 6 to 9 % of the GPU ScenePass at 10000 objects. Extend `MDI::BatchBuilder`, never build a second
  indirect path. What it does not cover yet: the LIT lists (`lit-lists-drawn-per-batch-without-mdi`, ~45 ms on a
  forest) and the instanced batches (drawn per object: an indirect command per instance VBO needs the instance VBO
  bound per batch).
- Dynamic rendering (`vulkan-sync2-dynamic-rendering.md`) is the lever that makes ordering by
  pipeline layout worthwhile.

## Origin

Inherited from the historical root `TODO.md`.
