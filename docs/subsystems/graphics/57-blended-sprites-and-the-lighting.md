# The blended sprites and the lighting: a smoke of particles (2026-12-27)

> A smoke in the fog is doc [58](58-the-air-in-front-of-the-sprites.md). The volumetric media are docs [49](49-the-volumetric-flame.md) to [55](55-the-films-of-the-explosions.md). The anti-aliasing: doc 13-12 § 06. The combine pass:
> [`post-processing-pipeline.md`](../../post-processing-pipeline.md) § 3b.

A smoke of particles is a crowd of sprites blended over the scene, drawn in one instanced draw. Until 2026-12-27 it could not be lit at all, and it was black before the sky and white before a
building, lit or not. Four causes, each one hiding the next.

## The four rules

| What was wrong | The rule since | Where |
|---|---|---|
| An instanced sprite carries a position and a scaling, never a matrix; everything which asked its WORLD position read the matrix attribute: no valid pipeline (`VUID-VkGraphicsPipelineCreateInfo-Input-07904`) | One function gives the matrix of a vertex for every path, the sprite's own included; a matrix attribute asked for a sprite is refused at the generation, with a trace | `AbstractVertexStage::resolveWorldModelMatrix()`, `declare(const InputAttribute &)` |
| The sprite wrote its normal and its colour into the G-buffer: the indirect light lit the building BEHIND with the white of the smoke, and nothing lit what stood before the sky | **A blended sprite which writes no depth is no surface**: the G-buffer keeps what stands behind | `SceneRendering::isFloatingOverlay()` |
| The provider of the indirect light (`SSGI`, `RTGI`) takes the ambient light of the raster over, and never reaches what the G-buffer does not hold | Such a sprite keeps its own, whatever provider runs | `LightGenerator::keepIndirectDiffuse()` |
| The light, the occlusion and the reflections of the surface behind are laid after the smoke, over it; the anti-aliasing did not know a smoke was there | The sprite tells **how much of the pixel it covers**, in the green of the reactive mask | `SceneRendering::writesCoverage()` |

The green is `a + covered × (1 − a)`, whatever the order of the particles; a blended surface drawn over them (a pane) takes its share back, a glass takes it whole. Three readers:

- **`CombinePass`** hides what a snippet gives the surface behind by that share: `CombineContribution::appliesToSurface`, true for the eight occupants of the lighting slots. ⚠️ A new effect which lights or
  shades the surface of the G-buffer says it too, or its light goes through the smoke. A frame without a mask (no velocity) generates the shader of before.
- **`TAA`** clips the whole of its history as soon as a pixel is covered, and tags it (doc 13-12 § 06).
- **The passes which lay the haze and the fog** lay as much less of their light (doc [58](58-the-air-in-front-of-the-sprites.md)).

The sun: such a sprite keeps its forward pass per light. The resolve which shades the sun once per pixel (doc [56](56-deferred-directional-lights.md)) reads the G-buffer before the translucent objects are drawn, and writes the RED of
the same mask alone. A sprite which is cut out and not blended is a surface: the resolve lights it.

## What it applies to

- **A sprite which writes its depth stays a surface**, blended or not (a figure standing in the scene): what reads the G-buffer finds the two together. `disableDepthWrite(true)` on the renderable instance is what
  makes a smoke of it.
- A sprite which ADDS its light (`BlendingMode::Add`, a flame, a spark) leaves the G-buffer alone too, and covers nothing. It asks the temporal
  anti-aliasing to clip its history, in the red of the mask (doc 13-12 § 06, 2026-12-28).
- **It is drawn from an opacity of 0.002 on**, where every other blended material starts at 0.01: in full sun one hundredth of a white smoke is brighter than a wall in the shade, and the floor drew its outline.
  ⚠️ A sprite which ADDS its light keeps the 0.01 (2026-12-28). A compressed texture gives 1 / 255 of alpha to some of its empty texels, whose colour is
  filled from their neighbours: at the thousands of nits of a flame they were large coloured squares around it (`sprite`, from 2026-12-27 to 28).
  Half a code of the mask, so that all which is drawn tells the anti-aliasing it is there (`SceneRendering`, `CoveredTagThreshold` of `TAA.cpp`).
- A smoke must be declared lit in both places: `"Lit": true` in the manifest of the sprite (without `AutoIllumination`), `enableLighting()` on the renderable instance.

## Known gaps

- The order around a water, and what a smoke before the sea becomes: doc [59](59-the-water-and-what-stands-before-it.md).
- **A smoke is not mirrored**, in either lane. The screen-space reflections take it out of the picture they read since 2026-12-27 (doc [13-12 § 11](13-12-post-processing-effects/11-ssr.md)); before, it was a paint on the wall behind.
- **The light of an additive sprite lingers in the history of the TAA**: it covers nothing, so it tags nothing. Item
  [`particles-and-translucents-report-no-motion`](../../todo/particles-and-translucents-report-no-motion.md).
- The volumetric flames and explosions are drawn after the combine pass: they hide nothing of what it lays, and have their own way (docs 49, 50, 54).
- A translucent MESH (a glass) is not concerned: it stays in the G-buffer as before.
- A material written in a file which displaces its vertices (`displace()`) is refused on an instanced sprite, with a trace: that path still asks for a matrix attribute (read
  from the code, not run).

## Proof and cost

Run `2026-12-27-rtx-3070-ti-lit-particle-smoke`: eleven scenes which draw particles or sprites, four of them in both lanes, 0 `VUID-` with the validation layer loaded. A smoke grenade in `city` costs what it cost before, in both lanes. On
Windows (RTX 3500 Ada, both lanes, run `2026-12-27-rtx-3500-ada-live-dust-and-lit-smoke`): 0 `VUID-`, the defect of the fog found there, corrected since (doc [58](58-the-air-in-front-of-the-sprites.md)). On macOS (Apple M6, run
`2026-12-27-apple-m6-live-dust-and-lit-smoke`): 0 `VUID-`, and pale lines around a smoke in full sun, corrected since (run `2026-12-27-rtx-3070-ti-smoke-in-full-sun`) and gone there too (run `2026-12-27-apple-m6-smoke-in-full-sun`). Not run on AMD.

## Parity

Unreal Engine 5 and Unity HDRP draw their translucent objects after the indirect light, never write them in the G-buffer, and light them by a volume of ambient light. Here the indirect light is laid after them and hidden by
as much as they cover: the same picture for one pass, without cutting the frame. Their smokes also get a softer light, the same on both faces (Unreal's *Volumetric Non Directional*, Unity's six-way lighting): here a particle is
lit as a flat card turned to the eye, below them.

## Trying it

`light-and-shadow-debug`: `particles=smoke` (the blended smoke of the store), `particles=cutout` (rings cut by a material written in a file, whose bands follow the height in the world: level from a ring to the next, or
the instanced sprites give a wrong world position). `city`: the smoke grenade, by day.
