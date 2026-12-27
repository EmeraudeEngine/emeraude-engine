---
id: a-smoke-before-the-sea-disappears
title: A smoke of particles in front of the sea disappears
status: open
priority: high
scope: Graphics/Renderer (order of the translucent objects and of the grab pass), Scenes/Scene.rendering
opened: 2026-12-27
tags: [particles, sprite, smoke, sea, translucent, parity]
---

# A smoke of particles in front of the sea disappears

## Why

`city`, the clock at noon and stopped, free fly at (24, 120, 0) looking at (24, 114, −400), f/16, 1/250 s, ISO 100, a missile fired: its smoke covers the sky and the buildings, and is cut straight at the horizon of the sea and along
the outline of each tower. Not a speck of it is seen on the water. The same before and after the grid of doc 58 (RTX 3070 Ti, screen-space lane, pictures of 2026-12-27).

The mechanism, read from the code and not proven by a change: the frame draws the blended objects, copies the picture, then draws what is seen through (`Scene::renderTranslucentGB()`: the sea, the glasses) over them, whatever
stands nearer. A smoke writes no depth: nothing tells the sea it is there. What the sea shows through itself holds the smoke, but deep water lets none of it through. A glass in front of the smoke is right; one behind it would hide it the same way.

Unreal Engine 5 draws its single layer water before every translucent object; there a smoke stands over the sea.

## What remains

- Decide the order with the owner: the sea first (its copy then holds the opaque scene alone), the blended objects after it, the glasses last; or the blended objects cut in two by distance, those in front of the surface seen through drawn after it.
- What the choice touches: the light of the sprites and their coverage (docs 57, 58: `SpriteLightRole::Hides`), the frame cut around the glass (`EffectSlot::isPreTranslucencySlot()`), the volume of an underwater view.

## References

Graphics docs [57](../subsystems/graphics/57-blended-sprites-and-the-lighting.md) and [58](../subsystems/graphics/58-the-air-in-front-of-the-sprites.md).
