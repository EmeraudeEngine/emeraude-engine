---
id: fog-takes-the-smoke-for-its-background
title: The fog of a scene is laid over the smoke of an explosion at the distance of what stands behind it
status: open
priority: high
scope: Graphics (EffectSlot, Effects/Atmosphere — VolumetricMedia, AtmosphericFog, VolumetricScattering)
opened: 2026-12-27
tags: [explosion, flame, clouds, fog, participating-medium]
---

# The fog of a scene is laid over the smoke at the distance of what stands behind it

## Why
A defect one sees, on every machine. In `light-and-shadow-debug` (it adds `AtmosphericFog` and `VolumetricScattering`), a barrel held at 200 ms: the smoke darkens where the sky is behind it and
keeps its colour where a trunk, a sphere or a wall is behind it. The outline of the trunk is cut in the smoke with sharp edges, and the horizon goes across it. With `PostProcess.disable(Fog)`,
nothing of it is left (2026-12-27, RTX 3070 Ti, pictures side by side; first seen on Apple M6).

The slot `LocalMedia` runs before `Fog`, which reads the depth buffer: a medium writes none, so its light is fogged as the surface behind it. It was accepted for the clouds
(`EffectSlot::LocalMedia`), far away and as large as the sky. It is false for a fire a few metres away.

Not concerned: a scene without the `Fog` slot, and the haze of the physical sky (`AerialPerspective` runs BEFORE the media).

## What remains
1. The owner chooses the way:
   - the media run AFTER the fog, and each step of their march takes the fog of its own distance: right for the fire, the smoke and the clouds;
   - the fog reads a distance the media publish (one per pixel, weighted by what they hide): cheaper to write, approximate where the smoke is thin.
2. The light shafts (`VolumetricLight`) and `VolumetricScattering` sit between them: read what each one expects of the order (`EffectSlot.hpp`).
3. Proof: the two pictures above, a cloud in the fog, both lanes, 0 `VUID-`.

## References
`src/Graphics/EffectSlot.hpp` (`LocalMedia`, `Fog`), graphics docs 50 and 13-12 § 12, runs `2026-12-27-apple-m6-fire-in-the-reflections`, `2026-12-27-rtx-3070-ti-fire-in-the-reflections`.
