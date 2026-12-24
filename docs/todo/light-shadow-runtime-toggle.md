---
id: light-shadow-runtime-toggle
title: The shadow of one light switched at runtime — the engine lights right, no command exposes it
status: open
priority: high
scope: Scenes/Component/AbstractLightEmitter, Scenes/Scene.lighting.cpp, shadow passes
opened: 2026-09-27
tags: [shadows, lights, csm, console]
---

# The shadow of one light switched at runtime — the engine lights right, no command exposes it

## Why

`AbstractLightEmitter::enableShadowCasting(bool)` is public but the engine calls it with `true` only, at the creation of a light. Called
with `false` on a running scene, it darkened the frame: on `forest` (2026-09-27), the cascaded sun switched "off" took the mean luminance
from 121 to 104 and the floor looked entirely shadowed. The console command that would have exposed it (`<Light>.setShadowCasting`) was
withdrawn before its release for that reason.

**The defect is fixed (2026-12-24), and its cause was not the one written here.** The item said that the light passes went on sampling a
map nobody refits. They do not: `Scene::renderLightedSelection()` takes the pass without shadow as soon as the flag is off. That pass read
the block of a cascaded sun at the wrong offsets, and the sun lit nothing. With one block for every directional light
([`../shadow-mapping.md`](../shadow-mapping.md) § *One uniform block for every directional light*), measured on
`light-and-shadow-debug`: the sun which stops casting lights without shadow (177.3 / 255 in the lower half of the frame, 169.8 with
its shadow, 64.8 without the sun), and the picture of before comes back when it casts again.

## What remains

- [ ] The owner decides whether a command switches the shadow of ONE light (Unreal: `Cast Shadows` of a light, Unity: `Light.shadows`, both at
      runtime). The shadow maps of every light already have theirs (`Core.RendererService.setShadowMapsEnabled()`).
- [ ] If so, before exposing it (read in the code, not measured):
      - the matrix of a classic directional light and of a spot follows a move only while the light casts (`DirectionalLight::move()`,
        `SpotLight::move()`): it must be computed again when the light casts again;
      - the shadow map is still rendered for nothing: suspend it, once its other readers are checked (`VolumetricScattering`,
        `VolumetricClouds`, `WaterVolume` march the sun's cascades, which are not refitted any more);
      - a point and a spot light, never tried.

## ⚠️ Traps

- Compare at a PINNED exposure and look at the image: under auto-exposure a darkening can be absorbed.
- Test both lanes AND `setLightingMode("None")`: the RT lane reads the same flag through `LightSet`.

## References

- `src/Scenes/Component/AbstractLightEmitter.hpp` `enableShadowCasting()`.
- `src/Scenes/Component/LightConsoleAdapters.cpp` (the note where the command would sit).
