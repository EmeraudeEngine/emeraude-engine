---
id: wetness-modifier-of-the-layered-material
title: Wetness — a modifier of the layered material (wet sand at the sea's edge, drainage lines, puddles)
status: in-progress
priority: unranked
scope: Graphics/Material
opened: 2026-12-28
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

## Done (2026-12-29): the fixed band

Graphics doc `63-layered-materials.md` § The wetness holds it: the keys `Wetness` and `Porosity`, the term
`HeightAboveWater`, S. Lagarde's model (owner: "Lagarde 2013, empirique", "Déduite de la rugosité + clé par couche",
"Terme "hauteur au-dessus de l'eau", niveau donné par la scène"), the sea's level in the view block, the C++ twin. The
testbed's `terrain` carries it; the owner saw it on the screen and kept it, the ground under the water darkened too ("Non
c'est très bien en dessous de l'eau aussi"). Verified on Linux (RTX 3070 Ti) only: macOS, Windows and AMD are owed.

## Done (2026-12-29): the wetness which follows the waves

Owner, 2026-12-29, looking at the fixed band: "Est-ce qu'on peut rendre le niveau du mouillage dynamique en fonction des
vagues ?", then, to "both levels, in that order, or one of them?": *"les deux"*. Graphics doc `63-layered-materials.md`
§ The wetness which follows the waves holds both, with the owner's three decisions (*"Portée des vagues dessinées"*, *"Une
fonction moteur partagée"*, *"Brillance + normale aplanie"*) and what was refused: the key `Waves` of the term
`HeightAboveWater`, the key `Sheet` of the wetness, the need `SeaWaves` and its four functions, the waves in the view
blocks, `waveHeight` of the C++ twin, `waves` in `getSea()`'s answer. The testbed's `terrain` carries it. Verified on Linux
(RTX 3070 Ti) only.

## What remains

- A sand which DRIES behind a wave (a trail which fades) needs a memory of the past, a persistent texture of the shore:
  neither Unreal Engine 5 nor Unity has one built in; not proposed, the owner was not asked.
- Other terms for the rule: a painted mask (the drainage lines, puddles); today a `Slope`, an `Altitude` and a `Noise` may
  already multiply the height above the water.
- The rays: delivered on 2026-12-30 (doc 63 § What the rays see): a hit evaluates the same modifier, the band and the sheet
  which follow the waves included; proven on Linux by a wetness border seen in a mirror. Left: a hit of a terrain is on its
  ray-tracing proxy, lower than the drawn surface by the relief depth, so its height above the water is lower by that much;
  not measured against the border.
- Live tuning: the numbers of the wetness are words of the block, no console command writes them yet (to be proposed with
  the one of the layers).
- macOS, Windows, AMD.

## ⚠️ Traps

- A sea whose surface moves answers the FLAT level on the CPU (`Renderable::AbstractSea::getLevelAt()`): the C++ twin of the
  term "height above the water" reads the mean level, and the height of the waves is a number its caller gives
  (`getSea()`'s `waves`).

## References

- The references as read on 2026-12-28. Unity: a wetness DECAL placed by hand (a Shader Graph sample, darker colour and
  higher smoothness, no texture read), unrelated to its water system
  (<https://docs.unity3d.com/Packages/com.unity.shadergraph@17.2/manual/Shader-Graph-Sample-Production-Ready-Decal.html>).
  Unreal: nothing built in was found, the wet sand is written in the landscape's material. A film that follows the waves would
  be above both. S. Lagarde's article was read on 2026-12-29 and is the model (doc 63).
- `docs/todo/multi-layer-splat-material.md` § The architecture (third round).
