---
id: sprite-texture-clamp-to-edge
title: Check sprite texture clamping to edges
status: open
priority: medium
scope: Graphics/Sprite
opened: unknown
tags: [sampler]
---

# Check sprite texture clamping to edges

Priority: medium by owner decision (2026-10-13), although a defect.

**Code re-read (2026-11-24, engine `develop` 94632582): unchanged.** The three `addressMode*` lines of
`AnimatedTexture2D.cpp` are still commented out (in `AnimatedTexture2D::createTexture()`) and `SpriteResource.cpp` sets no wrap mode: every
sprite still samples with REPEAT. The symptom on screen (an edge texel bleeding around the quad) is still not
looked at.

## What remains

- [ ] Verify the sampler addressing used by sprites: an edge texel bleeding around the quad is the
  usual symptom of a wrong wrap mode.

**Code reading (board audit, 2026-10-13): every sprite samples with REPEAT.**
- `SpriteResource::load()` (`SpriteResource.cpp`) builds the sprite material from a `Texture2D` or an `AnimatedTexture2D` and never
  sets a wrap mode.
- `AnimatedTexture2D::createTexture()` (`AnimatedTexture2D.cpp`): the three `addressMode*` lines are commented out, so the sampler keeps the
  `Renderer::getSampler()` defaults, `VK_SAMPLER_ADDRESS_MODE_REPEAT` (set in `Renderer::getSampler()`, `Renderer.cpp`).
- `Texture2D::createTexture()` (`Texture2D.cpp`) honours the texture's own wrap modes, but they default to `WrapMode::Repeat`
  (the `m_wrapU` / `m_wrapV` initializers of `TextureResource::Abstract`, `TextureResource/Abstract.hpp`) and only the glTF loader sets them (`GLTFLoader::loadMaterials()`, its `setWrapModes()` call, `GLTFLoader.cpp`): a store
  sprite repeats too.
- Expected effect (not yet measured): with linear filtering, the opposite edge of the frame bleeds into the
  quad border. What remains: CLAMP_TO_EDGE for sprites (both texture kinds), proven by an edge A/B capture.

## ⚠️ Related

The engine already paid for a sampler-cache key collision once: `Renderer::getSampler()` used to
key on the identifier STRING and skip the setup lambda on a hit, so an explicitly requested
`CLAMP_TO_BORDER` was dead code (fixed — the key is now a hash of the `VkSamplerCreateInfo`
contents). Before concluding anything here, check which sampler the sprite really gets.

## Origin

Inherited from the historical root `TODO.md` (no date, no measurement).
