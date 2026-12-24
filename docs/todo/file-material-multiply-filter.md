---
id: file-material-multiply-filter
title: Graphics — a file material as a filter that multiplies the picture ("Multiply")
status: parked
priority: unranked
scope: Graphics
opened: 2026-12-24
tags: [graphics, saphir, materials, blending, sprites]
---

# Graphics — a file material as a filter that multiplies the picture ("Multiply")

## Why

A stained glass, a painted shadow, a tint: a surface no light reaches, which multiplies what is behind it by its colour. Unreal's
*Modulate* (unlit in practice). A file material refuses `"BlendingMode": "Multiply"` today
([graphics topic 46](../subsystems/graphics/46-materials-written-in-a-file.md) § A blended surface).

**Parked by the owner, 2026-12-24**: "met multiply en item, s'il ne sert qu'aux sprites dans l'idée, on verra plus tard. De toute
façon, il y a un gros travail de fond à faire avec les sprites, parce qu'ils sont extrêmement lents en raytracing." To take up
with the work on the sprites.

## What remains

- Decide what the filter is (the owner chose, before parking: unlit, the factor `mix(1, albedo, opacity)`, the alpha the opacity).
- Write it, and prove it in BOTH lighting lanes against the same scene without the filter: no pixel may get brighter.

## ⚠️ Traps (a first attempt, 2026-12-24, RTX 3070 Ti, not committed)

- **A lit material in `Multiply` burns the picture**: the pipeline multiplies the destination by the source, and a lit surface
  writes a radiance in nits (the mean of the picture from 42 to 148 out of 255).
- **The material's unlit veto stops at the generator.** `SceneRendering::isLightingRequested()` honours
  `Material::Interface::isUnlit()`, but the scene does not: `Scene` sorts a layer into the lighted lists and
  `Scene::prepareRenderPassTypes()` prepares the lighted pass types on the INSTANCE's lighting switch alone. An unlit material on
  an instance that asks for lighting is then drawn by one additive pass per light (the filter came out white), and once the sort
  is corrected alone it is not drawn at all ("There is no suitable render program"): the simple pass was never prepared. Both
  places were corrected in the attempt and the filter then tinted the picture as expected in the lane without ray tracing. The
  correction reaches every unlit material of the engine (sky box, sprites, WAD levels, the image viewer): no demo using them was
  run with it. Read from the code and seen on the filter only: whether an existing unlit material is drawn wrong today on a lit
  instance was not checked.
- **In the ray-traced lane the filter made the picture BRIGHTER** where it stood: under the bulb alone, 5657 of the 6583 changed
  pixels brighter than with the same filter at opacity 0 (mean 5.4 / 5.6 / 8.0 against 4.0 / 3.1 / 3.1 out of 255). Cause not
  found. A lead, not verified: the filter writes the depth and the G-buffer, and the traced indirect lighting is applied on it.
  ⚠️ That comparison is not clean: the filter at 0.6 casts a shadow and the one at 0 does not.

## References

- Item [`saphir-surface-materials`](saphir-surface-materials.md), part 4.
- `Vulkan::GraphicsPipeline::configureColorBlendState()` (`Multiply`: ZERO, SRC_COLOR), `Saphir::Generator::SceneRendering`
  (the pre-exposure exemption of a `Multiply` material).
