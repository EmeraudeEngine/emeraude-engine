---
id: translucent-surfaces-write-depth
title: Graphics — a blended surface writes the depth by default
status: open
priority: unranked
scope: Graphics
opened: 2026-12-24
tags: [graphics, blending, depth, parity]
---

# Graphics — a blended surface writes the depth by default

## Why

A blended material (`StandardResource` with an opacity, a file material with a `BlendingMode`) writes the depth unless the
INSTANCE turns it off (`Vulkan::GraphicsPipeline::configureDepthStencilState()`, `isDepthWriteDisabled()`). Unreal (*Translucent*)
and Unity (*Surface Type Transparent*) do not write it by default: there a transparent surface behind another one, drawn in the
wrong order or crossing it, is still blended; here it is hidden. Noted when the blended file material was decided (owner,
2026-12-24: "comme le moteur aujourd'hui" for that lot, the gap to be an item). Read from the code, not measured.

## What remains

- Measure it: two blended surfaces crossing, and one inside the other (a glass in a glass), against what the references draw.
- Decide the default and where the choice lives (the material, the instance, both), with what depends on the depth of a blended
  surface today: the post-processing that reads the depth behind a glass, the grab pass, the shadow of the rays.

## References

- [Graphics topic 46](../subsystems/graphics/46-materials-written-in-a-file.md) § A blended surface.
- Item [`saphir-surface-materials`](saphir-surface-materials.md), part 4.
