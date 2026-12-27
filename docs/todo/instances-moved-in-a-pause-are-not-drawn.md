---
id: instances-moved-in-a-pause-are-not-drawn
title: An entity of several instances moved during a pause stays drawn at its old place
status: open
priority: high
scope: Scenes/Component/MultipleVisuals, Graphics/RenderableInstance/Multiple
opened: 2026-12-27
tags: [instancing, editor, pause]
---

# An entity of several instances moved during a pause stays drawn at its old place

## Why

`MultipleVisuals::processLogics()` alone sends the instances' matrices to the GPU (`updateVideoMemory()`), and a pause does not run it. Moved during a pause, by the console (`setNodePosition()`) or in the editor, the entity stays
drawn at its old place until the scene runs again; an entity of one instance follows at once. Seen on 2026-12-27 on four crates of `light-and-shadow-debug`
([the run](../rundb/2026-12-27-rtx-3070-ti-file-material-displace-wind-skin-instances.md) § Observations).

In the editors of Unreal and Unity an instanced component follows its gizmo at once.

## What remains

- [ ] Send the matrices where the state is published for the render (`publishStateForRendering()`), or on the change itself, with the frames in flight that still read the old ones in mind.
- [ ] Check the motion vectors of the frame that follows: a thing moved in a pause has no speed.
