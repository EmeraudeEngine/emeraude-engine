---
id: lit-particles-pipeline
title: Graphics — a LIT particle emitter has no valid pipeline
status: open
priority: high
scope: Graphics
opened: 2026-09-28
tags: [graphics, particles, measured]
---

# Graphics — a LIT particle emitter has no valid pipeline

## Why

Measured on projet-alpha's `citadel` (2026-09-28): a `Component::ParticlesEmitter` on the store's
`smoke_001` sprite, its renderable instance switched to lit (`enableLighting()`, or a sprite
manifest declaring `"Lit": true`), fails to build its program:

- `VUID-VkGraphicsPipelineCreateInfo-Input-07904` × 20: the vertex shader declares inputs at
  locations 9 and 10 that the particles' vertex input state does not provide;
- `ShaderGenerator: Unable to finalize the graphics pipeline of the program 'RenderableInstanceAmbientPass'`;
- the emitter draws nothing in the colour passes — but its SHADOW pass pipeline is valid, so it
  still casts a dark streak (seen on the keep's wall).

Smoke under a photometric exposure needs to be lit (a self-lit sprite with no emissive strength
is ~1 nit, black at dusk): no smoke on `citadel` until this is fixed.

Seen again on 2026-12-26 in projet-alpha's `city` (day, RTX 3070 Ti), where a user meets it at each missile: the launcher's trail is this
same self-lit `smoke_001`, sixteen particles per cycle right in front of the camera. With the temporal anti-aliasing off, the smoke is BLACK
where the sky is behind it and WHITE where a building or a tree is; with it on, the same shot is a pale veil, the sky turned dark blue, and
black or white lines around every silhouette. Both lighting lanes show it, and so does the engine from before the explosions followed their
surface. The black is the 1 nit above; ⚠️ why the same smoke is white in front of the geometry is NOT established (the first thing to look at:
what the lighting passes add to a pixel whose depth and G-buffer are those of the surface behind the smoke). To reproduce: the missile launcher,
aimed at a facade, twenty to fifty frames after the shot.

## What remains

- [ ] Find which per-instance attributes the lit program expects at 9/10 (the instanced sprite path
  vs the lighting generator) and what the particles VBO carries. Lead (2026-10-13, by reading):
  locations 9 and 10 are `ModelMatrixR0` / `ModelMatrixR1` of the vertex attribute enum
  (`src/Graphics/Types.hpp`, `enum class VertexAttributeType`) — the per-instance model matrix rows, which the particle VBO does
  not carry.
  Found (2026-12-24, by reading, in the review of the file materials): the WORLD SPACE of the vertex stage.
  `AbstractVertexStage::synthesizeVertexPositionInWorldSpace()` and `resolveWorldModelMatrix()` test `isInstancingEnabled()`
  alone, declare `InputAttribute{ModelMatrixR0}` and write `vaModelMatrix * …`; `declare(InputAttribute)` accepts a matrix
  attribute as soon as instancing is on. For a billboard, `VertexBufferFormatManager::getVertexBufferFormat()` declares
  `ModelPosition` and `ModelScaling` only in binding 1 (a sprite's instance buffer holds nothing else), and nothing compares the
  stage's inputs with the format. Whatever asks an instanced sprite for `PositionWorldSpace` or a world-space vector reaches it:
  the lit path, and a material written in a file (`Material::ShaderResource` asks for the world position in its picture
  program whatever it requires, and in its shadow program for a cutout that requires `WorldPosition` / `WorldNormal`).
  The fix to make: split the instancing branch of those functions (and of `synthesizeModelScale()`, which reads the same
  attribute) on `isBillBoardingEnabled()` — `prepareSpriteModelMatrix()` then `ShaderVariable::SpriteModelMatrix`, as
  `prepareModelViewProjectionMatrix()` does and as the light-space position was fixed in June 2026
  (`docs/caution-points.md` § *Lit Sprite Shadow-Map Vertex Shader*); and make `declare(InputAttribute)` refuse a model
  matrix attribute when billboarding is on, so that a forgotten path fails at generation with a trace.
- [ ] Make the lit path valid for particles, or refuse it explicitly.
- [ ] Prove it with a material written in a file too (owner, 2026-12-24: its own lot): an instanced sprite carrying one, in the
  picture and in the three kinds of shadow map, 0 `VUID-`. The sprites of the stores build their own material: only application
  code gives a sprite a file material today (`SpriteResource::load(material, …)`), so the proof needs a scene of its own.
- [ ] Then the store's `smoke_001` manifest can be declared lit, and `citadel` gets its smoke back (projet-alpha
  `src/Builtin/Citadel.cpp`: the "No smoke" note in `Citadel::onBuilding()` documents the omission).
