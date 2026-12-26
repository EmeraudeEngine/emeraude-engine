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

`terrain` on an RTX 3500 Ada Laptop (i7-13850HX, Release, 1280×720): with the shadows of the imposters (`distant-tree-shadows=true`, the default) 50 images per second at 460 and
760 m, 58 without them, on a GPU loaded at 70 % and 55 %. On the RTX 3070 Ti (i9-14900K, Linux) and on the Apple M6 the same lot is faster than what it replaced at 460 m.

**The cause, measured 2026-12-25** ([the run](../rundb/2026-12-25-rtx-3500-ada-imposter-lit-after-the-filter-validation.md)): the rendering thread. It fills one core with or without these shadows, 17 ms per
image without them and 19.3 to 20.3 ms with them. The difference is in `Scene::castShadows()`: 1.5 to 1.9 ms of draws of the far casters against 0.2, and a longer selection.

Since the static entities are at rest (2026-12-26, [the run](../rundb/2026-12-26-rtx-3500-ada-static-entities-at-rest-validation.md)): 59 to 63 images per second at 460 m with these shadows, against 51 before. The
rendering thread is still full, 15.3 to 16.5 ms per image.

## What remains

- **The bulk is not these shadows**: it is the lists of the frame, rebuilt from nothing at every image, item `render-lists-rebuilt-every-frame-cpu-cost`. Bring the thread down there first, then
  measure these shadows again.
- What stays their own: the number of draws of the far casters, one per batch and per cascade. Unreal draws the far casters of a forest from GPU-driven instance culling, Unity HDRP from its
  GPU Resident Drawer: neither pays a CPU cost per far tree.
- The A/B on the same machine: the CPU time of the rendering thread per image, and the images per second.

## References

- Graphics topic 24-15e § *The shadow of an imposter*; `src/Scenes/Scene.rendering.cpp` (`Scene::castShadows()`, `Scene::populateShadowCastingRenderList()`); item `gpu-frustum-culling`.
