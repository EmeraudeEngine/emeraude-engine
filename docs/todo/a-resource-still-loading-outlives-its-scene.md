---
id: a-resource-still-loading-outlives-its-scene
title: A resource still loading when its scene is deleted stays in memory
status: open
priority: high
scope: src/Resources/ (Manager, Container), src/Core.cpp (the answer to SceneDestroyed)
opened: 2027-01-01
tags: [resources, gpu-memory, lifetime, defect]
---

# A resource still loading when its scene is deleted stays in memory

## Why

`Core` purges the unused resources once, when a scene is destroyed (`Resources::Manager::unloadUnusedResources()`, which releases what nobody else holds). A resource still loading at that moment is held by its loading: the purge leaves it, it finishes
loading, goes to the device, and nothing purges again before the next scene destruction.

Measured on an RTX 3070 Ti (2027-01-01): an OBJ opened in the viewer and its scene deleted at once leaves the sky box, two cubemaps, a material and a geometry, 128 MiB on the device, for a file nobody looks at any more. Deleted 2 s later: nothing is
left. Deleted 1 s later: one or the other, according to the run. It does not grow: the next scene deletion releases them. Unreal Engine collects its unused objects periodically and Unity at each scene change; neither keeps the memory for as long as the application stays on the next scene.

## What remains

- Decide the mechanism (owner): purge again once the loadings that ran during the deletion are over, or cancel the loading of a resource nobody asks for any more.
- Proof: the series above, the scene deleted at once, after 1 s, then after 4 s: the same memory in the three cases.

## References

- `docs/subsystems/scenes/08-multi-scene-lifecycle.md` (the last reference, the known gap), run `docs/rundb/2027-01-01-rtx-3070-ti-viewer-scene-memory-released.md`.
