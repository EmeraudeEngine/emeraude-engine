---
id: rt-hit-uv-read-without-texture-coordinates
title: Ray tracing — the hit shaders read texture coordinates a geometry may not have
status: open
priority: high
scope: Scenes/SceneMetaData, Graphics/Effects (RTAlphaTestGLSL.hpp, RTR, RTGI)
opened: 2026-12-24
tags: [defect, ray-tracing, shaders, read-from-code]
needs: [ray-tracing]
---

# Ray tracing — the hit shaders read texture coordinates a geometry may not have

## Why

Read from the code on 2026-12-24 (the review of the file materials), **not reproduced**.

- `SceneMetaData::rebuild()` computes `primaryUVByteOffset` from the position and the normal / tangent-space flags alone
  (its `computeUVByteOffset` lambda): it never tests that the geometry HAS primary texture coordinates
  (`Geometry::EnablePrimaryTextureCoordinates`). For a geometry made of a position and a normal, the offset equals the stride.
- The shaders read it without a guard: `getHitUV()` → `readVertexVec2()` (`Effects/Shared/RTAlphaTestGLSL.hpp`) reads
  `vb.v[vertexIndex * stride + uvOffset]` through a buffer reference. `rtCandidateIsSolid()` does it for every alpha-tested or
  blended candidate, the hit shading of the traced reflections and of the traced global illumination for every hit.
- For such a geometry the two floats are the next vertex's position, and for the LAST vertex of the buffer they are past
  the end of the vertex data: an out-of-range read through a device address, which no robust-access feature covers.

No wrong picture is known: the value is used only when the material has a texture, and a `StandardResource` with a texture
refuses a geometry without coordinates (`checkPrimaryTextureCoordinates()`); since 2026-12-24 a material written in a file must
require `"UV"` to give a texture to the rays ([graphics 46](../subsystems/graphics/46-materials-written-in-a-file.md)). What is
left is the read itself, on every hit of a geometry without coordinates.

## What remains

- [ ] Reproduce: find a geometry without primary coordinates that enters the TLAS (a generated shape, a raw vertex resource)
  and confirm the offset and the stride the mesh table carries for it.
- [ ] Owner decision on the guard: the mesh table says "no coordinates" (a sentinel offset, or a bit) and `getHitUV()` answers
  zero without reading; or such a geometry never gets its coordinates read because no flag of its material asks for them.
  Unreal and Unity run generated hit shaders that read the attributes the mesh declares; a missing channel reads zero.
- [ ] Prove it: 0 `VUID-` with the GPU-assisted validation on a scene holding such a geometry, both lighting lanes untouched for
  the others.

## References

- `src/Scenes/SceneMetaData.cpp` (`rebuild()`), `src/Graphics/Effects/Shared/RTAlphaTestGLSL.hpp` (`getMeshAccessor()`,
  `getHitUV()`, `rtCandidateIsSolid()`).
- [Post-processing 26](../subsystems/graphics/13-12-post-processing-effects/26-every-ray-query-judges-its-alpha-tested-candidates-rtalphate.md).
