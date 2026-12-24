---
id: ray-types-have-no-visibility-mask
title: An object that casts no shadow still stops the traced shadow and occlusion rays
status: open
priority: high
scope: Scenes/SceneMetaData, Graphics/Effects/Lighting, Graphics/IrradianceProbeVolume
opened: 2026-12-24
tags: [ray-tracing, sprite, shadow, measured]
needs: [ray-tracing]
---

# An object that casts no shadow still stops the traced shadow and occlusion rays

## Why

`RenderableInstance::disableShadowCasting()` removes an object from the shadow maps, not from the rays. The TLAS admits an
instance on `isRayTracingDisabled()` alone, `SceneMetaData` gives every instance the mask `0xFF`, and every ray query
traces with the cull mask `0xFF`: a flame, which casts no shadow by its author's choice, darkens the ground through the
traced contact shadows and the traced ambient occlusion. In screen space it does not.

Measured (testbed `light-and-shadow-debug`, ray-traced lane, one pause, a cutout sprite whose shadow-map shadow is removed by
`Visual.setShadowDistance(…, 0.01)`, shown against hidden; ground pixels darker by more than 8 levels):

| Traced effects running | Darker pixels | Noise (shown against shown) |
|---|---|---|
| all | 3 741 | 110 |
| without the contact shadows | 967 | 110 |
| without the contact shadows and the ambient occlusion | 76 | 18 |

`game-logic` cannot show it: the flame lights the ground it would darken, and the scene has no main directional light.
Run: [`rundb/2026-12-24-rtx-3070-ti-animated-sprite-one-quad-delivered.md`](../rundb/2026-12-24-rtx-3070-ti-animated-sprite-one-quad-delivered.md).

**Unreal Engine 5 / Unity:** below both today. Unreal has per-component `cast_shadow`, `visible_in_reflections` and
`affect_dynamic_indirect_lighting` beside "Visible in Ray Tracing". Unity HDRP has a `LayerMask` per traced effect
(reflections, global illumination, ambient occlusion) and an 8-bit instance mask ANDed with the ray's inclusion mask.

## Owner decision (2026-12-24)

A self-lit sprite is seen by the REFLECTION rays only: the shadow, occlusion and indirect diffuse rays ignore it, its light
being its companion light's. The carrier is a mask per ray type: the TLAS instance mask and the cull mask of each query.

## What remains

- The mask bits (shadow, occlusion, indirect diffuse, reflection) and where an object's bits come from.
- The cull mask of every ray query: `RTAO`, `RTContactShadows`, `RTGI` (two), `RTR` (two), `IrradianceProbeVolume`.
- **To settle with the owner:** a self-lit sprite WITHOUT a companion light is a free emitter
  (graphics doc 13-12 § 42): it would stop lighting anything in the traced lane while SSGI still reads it.
- A cutout sprite that is matter (a character, a tree card) keeps its traced shadow.

## ⚠️ Traps

- An unlit emissive sprite is a LIGHT source for RTGI: excluding it from those rays changes the image, not only the cost.
- `setShadowDistance()` limits the shadow maps by distance; whether the rays should honour it is part of the same contract.

## References

- `Scenes/SceneMetaData.cpp` (`instance.mask`), `Graphics/Effects/Shared/RTAlphaTestGLSL.hpp`.
- [`docs/caution-points.md`](../caution-points.md) § *Every sub-geometry of a renderable is TRACED*.
