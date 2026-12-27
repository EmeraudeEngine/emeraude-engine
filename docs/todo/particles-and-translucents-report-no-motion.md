---
id: particles-and-translucents-report-no-motion
title: Particles and translucent surfaces give the temporal passes no correct motion
status: open
priority: high
scope: Scenes/Component/ParticlesEmitter, Graphics/RenderableInstance/Multiple, Saphir/Generator/SceneRendering
opened: 2026-09-26
tags: [taa, temporal, velocity, particles, translucency, owner-top-10]
---

# Particles and translucent surfaces give the temporal passes no correct motion

## Why

**Reported by the owner (2026-12-27)**: the TAA smears a lot on everything that is not directly a polygon: sprites, the
transparency around them, the volumetric effects, the sun's rays. His question: restrict the TAA to the polygons.
Where he sees it most: the `forest` demo, looking at the sky and the clouds with the god rays.
**With the TAA off, no smear at all is left (his test, same day)**: the TAA is the cause.

Found while analysing the TAA trails (2026-09-26). Every temporal pass (the TAA,
the RTGI/SSGI denoisers, the motion blur, a future upscaler) reprojects with the velocity G-buffer. Two
kinds of content write a wrong one:

- **Particles report zero object motion**: `ParticlesEmitter.hpp`, the `ParticlesEmitter` constructor (its `RenderableInstance::Multiple` is built through the instance-count constructor, which passes the flags `0` — `None`), and sprites are excluded from the motion
  history (`RenderableInstance/Multiple.cpp`, the instance-locations `Multiple::Multiple()` constructor: `EnableInstanceMotionHistory && !isSprite()`). A moving particle is reprojected as if it stood still.
  Since 2026-12-27 a BLENDED sprite which writes no depth (a smoke) is out of this item: it leaves the velocity of what stands behind it,
  tells how much of the pixel it covers, and the TAA clips and tags its history there (graphics doc 57). What is left of the particles:
  a sprite which ADDS its light (a flame, a spark) covers nothing and tags nothing, its light lingers in the history; and one which writes
  its depth (a cutout) still reports no motion: seen on an Apple M6 and an RTX 3500 Ada in `light-and-shadow-debug particles=cutout`, light and dark dots in the rings and faint arcs above them (2026-12-27; not
  tried with the TAA off).
- **Translucent surfaces overwrite the velocity and depth of what is behind them** (G-buffer blending off,
  `Saphir/Generator/SceneRendering.cpp` `SceneRendering::onGraphicsPipelineConfiguration()`, the G-buffer blend
  states: a translucent material's G-buffer attachments get `blendEnable = VK_FALSE`). The opaque surface seen through them loses its own motion
  and depth.

What each kind of content tells the TAA today (read in the code, 2026-12-27, not measured):

| Content | Its own motion | Asks to forget the history |
|---|---|---|
| Beams | no (masks the G-buffer) | yes, the reactive mask |
| Fire, smoke, explosions (`VolumetricMedia`) | no | yes, the media's own channel (`flameResponse()`) |
| Clouds (`VolumetricMedia` too) | none: reprojected with the sky or the surface behind | **no**, the channel is 0 without a flame |
| A file material that reads the time | the surface's | yes, 0.49 by default |
| Sprites and particles blended without a depth of their own (a smoke) | no (leave the G-buffer alone) | yes since 2026-12-27, the green of the reactive mask (graphics doc 57): the history is clipped, not dropped |
| Sprites which add their light, sprites which write their depth, `StandardResource` blended | zero, or the surface's | **no** |
| The sun's rays (`VolumetricLight`, `VolumetricScattering`), before the TAA in the chain | none: reprojected with the surface behind | **no** |

The history is rejected by DEPTH, which none of the rows marked "no" changes: their old light fades at the accumulation rate.

## The owner's proposal: the TAA on the polygons only

Right in its principle, and the mask for it exists (a reactive value of 1 IS "no TAA here"). As an all-or-nothing cut it has two
costs, hence a graded mask:

- the whole scene is drawn with a sub-pixel JITTER that the TAA averages. Where it is cut, the jitter shows: the pixel trembles;
- the polygons seen THROUGH a smoke or a ray lose their anti-aliasing with it.

So: a value in step with what the content adds to the pixel (its opacity, its light), and 0 where it is invisible. Unreal
Engine 5 (Responsive AA on a translucent material) and FSR 2 (reactive mask) do the same.

## What remains

1. Reproduce and measure first. `forest`, the sky, the clouds and the rays: camera parked, turning, then walking, with the TAA on,
   `clouds=false` and `sun-effects=false` in turn: which of the two smears, and by how much. Then a particle emitter over a detailed background, camera parked and then moving:
   `temporalCapture` with `Core/Graphics/PostProcessing/TemporalAA/DebugView` 1 and 3. Then a translucent pane
   over a moving object. Check that the wrong velocity really shows before changing anything.
2. The known answers, to present to the owner with measurements:
   - particles: a real per-particle previous position (the emitter knows it), or a "reactive" mask that
     lowers the history weight where they are drawn (FSR 2's reactive mask);
   - ⚠️ BOTH MECHANISMS EXIST SINCE 2026-09-28 (the beams needed them): `Material::Interface::writesGeometryBuffer()`
     (false = the G-buffer, velocity included, is masked — the surface behind keeps its own) and the REACTIVE MASK
     (`Material::Interface::reactiveMaskExpression()`, `R8G8_UNORM` attachment since 2026-12-27, green = the share a blended sprite covers, read by the TAA; `docs/subsystems/graphics/33-beams-lasers-and-electric-arcs.md`). What
     is left for this item is to decide WHICH particles / translucents use them (StandardResource has neither yet),
     and to measure;
   - the clouds: they stand at a few tens of metres and move with the sky's motion vector, wrong as soon as the camera
     TRANSLATES. Either a motion from the cloud's own distance, or a request in the media's channel (a CLIP, as for a flame);
   - the sun's rays: no material, so no mask today. Either the effect writes a value in step with its light, as `VolumetricMedia`
     does, or it is composited after the TAA (then its march needs a stable noise of its own, and its order with the fog, which
     attenuates it, is to be settled);
   - translucents: do not write velocity/depth at all (keep the opaque surface's), plus the same reactive
     mask for their own colour.

## ⚠️ Traps

- `VolumetricLight` averages its own mask over about 8 frames, without reprojection (`temporalAlpha` 0.2). It runs with the TAA off
  too, where the owner sees no smear: not the cause. Look at it again only if a trail is left once the TAA is corrected.
- Do not lower the history everywhere to hide it (`TemporalAA/Alpha`): the still polygons shimmer again.
- A glass at rest must keep its anti-aliasing: a blended surface that does not move needs no mask.

- Check the velocity SOURCE before the resolve: every trail fixed in September 2026 was a source reporting a
  wrong or missing previous position (the skinned pose per logic tick, the FFT ocean). Engine TAA resolve doc,
  § Trails under motion.
- `temporalCapture` renders at ~290 fps: projet-alpha `docs/temporal-stability-measurement.md` § 1e.

## References

- `docs/subsystems/graphics/13-12-post-processing-effects/06-the-taa-resolve-the-history-is-rejected-by-depth-never-by-co.md`
- `docs/todo/temporal-upscalers-fsr-xess-dlss.md` (an upscaler needs the same fix, or a reactive mask).
