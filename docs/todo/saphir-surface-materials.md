---
id: saphir-surface-materials
title: Saphir — materials from a supplied surface() function
status: open
priority: unranked
scope: Graphics/Material, Saphir
opened: 2026-12-23
tags: [shaders, materials, saphir-v2]
---

# Saphir — materials from a supplied surface() function

## Why

A new kind of material needs a C++ class implementing `Material::Interface`; Unreal and Unity take custom surface code
and keep the engine's lighting. Lot 4 of [`docs/saphir-v2-proposal.md`](../saphir-v2-proposal.md): the contract is its § 4, the decisions its § 1.

## Owner decisions (2026-12-24)

- **Name**: `Material::ShaderResource`, files in the `Materials` store.
- **Variants**: a material declares `Source` and `Parameters`, or names a `Parent` and gives only the values that change
  (Unreal's material instances). One class, one format.
- **Time**: `i.time` in this lot, on request; the scene's time, stopped by a pause.
- **Ray tracing**: constants, and the material's own textures named per role. A computed pattern stays invisible to the rays.

From lot 3, unless the owner objects: the keys `Source`, `Requires`, `Parameters`, the `u` prefix, an input not required is not computed.

## What the study found (2026-12-24, code read, nothing run)

- `MultiLayerMeshResource::parseLayer()`, `TerrainResource`, `BasicGroundResource`, `Scenes::DefinitionResource` and the console
  commands only look in the `StandardResource` container: one shared function must choose the material class.
- A program that fails is refused and its object is not drawn (`RenderableInstance::Abstract::getReadyForRender()`): there is no
  magenta fallback. Plan: a new text is first compiled in a small probe program, off the rendering thread, and adopted only if it
  passes; otherwise the version in use stays, or a built-in magenta `surface()` on a first load.
- `Renderable::ProgramCacheKey` and both generators' keys know a material by its layout hash and its flags: the hash of the source
  and of the parameters' declaration must join the three.
- Outside the deferred punctual lights, `surface()` runs again in each light pass. An opaque material without an advanced lobe can
  publish the deferred-lighting bit, as `StandardResource` does (graphics doc 38).
- Three lanes are free after `IBLSlotBase` in the 2D, cubemap and cascaded view blocks: the time fits without growing them. A plain
  2D shadow map binds no view block (`ShadowCasting::prepareUniformSets()`): an animated cutout must enable it.

## What remains

- [ ] The shared choice of the material class.
- [ ] `Material::ShaderResource`: uniform block, samplers and descriptor set layout derived from `Parameters`; `Parent`.
- [ ] `generateFragmentShaderCode()`, `setupLightGenerator()`, the geometry checked against `Requires`, the deferred lights.
- [ ] `generateShadowAlphaTestCode()` calls the same `surface()` when the alpha test is on.
- [ ] The source hash and the parameter layout in the program keys (scene, shadow, renderable).
- [ ] The time in the view block; the reactive mask of a material that uses it.
- [ ] The `RayTracing` block, exported through `exportRTMaterialData()` and `collectRTTextures()`.
- [ ] The probe compilation, the magenta material, the reload.
- [ ] Verify on Linux, Windows and macOS (MoltenVK), 0 `VUID-`.

**Done when** a `StandardResource` material rewritten as a file gives the same image, in both lighting lanes.

## ⚠️ Traps

- `LightGenerator::declareSurface*()` takes a variable NAME, never an expression.
- A procedural pattern does not appear in traced reflections or RTGI: a known gap, below Unreal and Unity (§ 4.4).
