---
id: wetness-modifier-of-the-layered-material
title: Wetness — a modifier of the layered material (wet sand at the sea's edge, drainage lines, puddles)
status: blocked
priority: unranked
scope: Graphics/Material
opened: 2026-12-28
blocked-by: [multi-layer-splat-material]
tags: [materials, terrain, water, shaders]
---

# Wetness — a modifier of the layered material

## Why

Owner, 2026-12-28: "Je voudrais d'ailleurs savoir s'il sera possible de gérer le mouillage du sable en bordure de mer." It
is: a wet sand is the same sand, darker and smoother (Ångström's model; H. W. Jensen, J. Legakis, J. Dorsey, "Rendering of
Wet Materials", Eurographics Workshop on Rendering 1999, <https://groups.csail.mit.edu/graphics/pubs/wet_materials_egwr99.pdf>).
It is therefore not a layer but a MODIFIER applied after the layers are blended and before the lighting: the albedo lowered,
the roughness lowered, and next to the water a film (the normal flattened). It wets whatever is there (sand, rock, mud),
without a texture and without VRAM.

## Owner decisions (2026-12-28)

- **Designed in from the start, delivered right after the layers**: the stage of modifiers and the term "height above the
  water" belong to `multi-layer-splat-material`; this item is taken as soon as the layers run. The order is the owner's; the
  priority was not ranked.
- **Two steps, each measured on the 8 GB card**: the fixed band above the mean level first, then the film that follows the
  waves.

## What remains

- The fixed band: the wetness from the height above the sea level, with its own terms (a mask for the drainage lines and the
  puddles). `terrain` (projet-alpha) carries it: sea at 200 m, a shore margin of 4 m.
- The film that follows the waves. The engine already gives the sea level and the three displacement cascades of the waves to
  the shaders that light what lies under a sea (`Saphir/Keys.hpp`, `seaWater`, `seaSurface`, the mirror of `Scenes::SeaLight`):
  they must reach the material's surface code, read inside the band only.
- The model of a wet surface is to be chosen from the references before any code (how much the albedo drops with the
  porosity, how the roughness follows the saturation), and its values measured against a reference picture the owner gives.
- The rays: a hit evaluates the same modifier (the mean values of the diffuse, the textures of the reflections).

## ⚠️ Traps

- A sand stays wet after the wave leaves: a film that follows the instantaneous height of the water flickers with every wave.
  The dark band goes up to the reach of the waves (the bound `seaSurface` carries); only the glossy film follows the water.
- A sea whose surface moves answers the FLAT level on the CPU (`Renderable::AbstractSea::getLevelAt()`): the C++ twin of the
  term "height above the water" reads the mean level.

## References

- The references as read on 2026-12-28. Unity: a wetness DECAL placed by hand (a Shader Graph sample, darker colour and
  higher smoothness, no texture read), unrelated to its water system
  (<https://docs.unity3d.com/Packages/com.unity.shadergraph@17.2/manual/Shader-Graph-Sample-Production-Ready-Decal.html>).
  Unreal: nothing built in was found, the wet sand is written in the landscape's material. A film that follows the waves would
  be above both. NOT read again that day: S. Lagarde's articles on wet surfaces (2013).
- `docs/todo/multi-layer-splat-material.md` § The architecture (third round).
