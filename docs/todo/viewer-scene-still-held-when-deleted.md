---
id: viewer-scene-still-held-when-deleted
title: A viewer scene is still held when it is deleted
status: open
priority: high
scope: src/Scenes/Manager.cpp (activateScene), src/Scenes/Viewers/ModelViewer.cpp, src/Scenes/Viewers/ImageViewer.cpp
opened: 2027-01-01
tags: [scenes, viewers, lifetime, gpu-memory, defect]
---

# A viewer scene is still held when it is deleted

## Why

`Scenes::Manager::deleteScene()` needs the last reference to the scene: otherwise the scene dies later, outside the GPU drain, and the resources purge that follows releases none of its resources. Two places of the engine break that rule and raise the error
"The scene '+ModelViewer' is still held 1 time(s) after its deletion !" (RTX 3070 Ti, 2027-01-01):

1. **A scene that replaces a viewer** (a JSON scene opened, a demo loaded over a model shown by a viewer): `Manager::activateScene()` tests `this->activeSceneSnapshot() != scene && this->deleteTransientScene()`; the snapshot is a temporary that lives
   until the end of the whole condition, so it holds the scene during its deletion.
2. **A file a viewer cannot show**: `ModelViewer::createScene()` (five places) and `ImageViewer::createScene()` (three) call `deleteScene(SceneName)` while their local `scene` holds it. Seen with an unreadable GLB, FBX and OBJ.

## What remains

- 1: take the comparison out of the condition. 2: release the local reference first, in one function of each viewer rather than at each place.
- Proof: no "still held" line for a JSON scene, then a demo, over each viewer, and for an unreadable file of each kind; the GPU memory returned by the purge, before and after (`Core.RendererService.getGPUMemory()`), on a heavy model.

## References

- `docs/subsystems/scenes/02-scenes-specific-rules.md` § Viewer Scenes, `docs/subsystems/scenes/08-multi-scene-lifecycle.md`.
