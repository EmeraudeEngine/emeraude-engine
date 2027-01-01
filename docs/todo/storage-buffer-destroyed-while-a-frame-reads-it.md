---
id: storage-buffer-destroyed-while-a-frame-reads-it
title: A storage buffer is destroyed while a frame still reads it, in the first images after a scene switch
status: open
priority: high
scope: src/Vulkan/DeferredDestructor.hpp, src/Graphics/Renderer.cpp, src/Scenes (SceneMetaData, SceneInstanceTransforms)
opened: 2027-01-01
tags: [vulkan, lifetime, validation, scenes]
---

# A storage buffer is destroyed while a frame still reads it, in the first images after a scene switch

## Why

A heavy scene replaced while it loads gives, in some runs:

```
VUID-vkDestroyBuffer-buffer-00922: can't be called on VkBuffer … that is currently in use by VkDescriptorSet … which is in use by VkCommandBuffer …
VUID-vkDestroyDevice-device-05137: 1 leaked object (the same buffer: the layer skips the refused destruction)
```

Without the layer, the GPU reads a freed buffer. The `VkDeviceMemory` of the buffer is refused as well in some runs (`VUID-vkFreeMemory-memory-00677`).

## What is known (RTX 3070 Ti, 2027-01-01)

- Reproduction: `Stage.loadDemo(citadel)`, 1 s, `Stage.loadDemo(default)`. Release: 3 runs of 7, one of them with the engine `59b945c1` (the only one run with it). Clang + AddressSanitizer build under a debugger, two instances side by side: 4 of 4; slowed down by more breakpoints, 0 of 1. It
  depends on the pace of the frames.
- When: 130 to 200 ms after the new scene is enabled, in two journals read.
- The stack (two runs): `Renderer::renderFrame()` → `DeferredDestructor::tick()` → `~Entry` → `~Buffer` of a `ShaderStorageBufferObject`. So the buffer WAS retired through the deferred destructor, and its delay was over while a descriptor set in use still named it.
- Not the scene's own teardown: `Scenes::Manager::deleteScene()` drains the GPU first.

## What remains

- Find who retired the buffer. What retires one of that type: `SceneMetaData` (the mesh, material, sub-geometry and ray tables), `SceneInstanceTransforms::ensureCapacity()` and its destruction, `PathDebugOverlay`, the skinning buffer of `RenderableInstance::Abstract`. Record the caller in the
  entry (a temporary probe) rather than with breakpoints: they hide the defect.
- Then decide: a set which must be rewritten or retired with its buffer, or a delay which does not cover the command buffer named by the message.

## References

- `docs/subsystems/vulkan/12-critical-deferred-destruction-contract.md`; run `docs/rundb/2027-01-01-rtx-3070-ti-scene-deleted-while-it-loads.md`.
