---
id: far-shadows-frame-pace-on-windows
title: The far shadows of a forest slow the frame on Windows while the GPU is a third idle
status: open
priority: unranked
scope: Scenes / Graphics (the shadow passes of the imposters, the CPU side of a frame)
opened: 2026-12-25
needs: [windows, nvidia, quiet-machine]
tags: [vegetation, imposter, shadows, performance]
---

# The far shadows of a forest slow the frame on Windows while the GPU is a third idle

## Why

`terrain` on an RTX 3500 Ada Laptop (i7-13850HX, Release, 1280×720, [the run](../rundb/2026-12-25-rtx-3500-ada-imposter-shadows-validation.md)): with the shadows of the
imposters (`distant-tree-shadows=true`, the default) 50 images per second at 460 m and 49 to 50 at 760 m, 58 without them. The sun's shadow maps take 2.7 ms and
1.1 ms more, but the GPU is loaded at 70 % and 55 %: it waits. On the RTX 3070 Ti (i9-14900K, Linux) and on the Apple M6 the same lot is faster than what it replaced at 460 m.

## What remains

- The CPU time of the rendering thread, with and without the far shadows (`distant-tree-shadows=false`), at 460 and 760 m: the recording of the shadow casters, the
  submission, or a wait. Hypothesis, not measured: something of the CPU side sets the pace near 17 ms and grows with the far casters.
- Then the fix, with its A/B on the same machine. Unreal draws the far casters of a forest from GPU-driven instance culling, Unity HDRP from its GPU Resident Drawer: neither
  pays a CPU cost per far tree.

## References

- Graphics topic 24-15e § *The shadow of an imposter*; `src/Scenes/Scene.rendering.cpp` (`Scene::populateShadowCastingRenderList()`).
