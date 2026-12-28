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
transparency around them, the volumetric effects, the sun's rays. With the TAA off, no smear at all is left (his test, same day).

**Done on 2026-12-28** (owner decision: one remedy per culprit; graphics doc 13-12 § 06, *What is no polygon and moves*): the clouds have a
motion of their own, the light shafts come after the resolve and their mask follows the camera, a sprite which ADDS its light asks for a
clip. A sprite blended without a depth (a smoke) was corrected on 2026-12-27 (graphics doc 57).

Two kinds of content still give the temporal passes (the TAA, the RTGI / SSGI denoisers, the motion blur, a future upscaler) a wrong motion:

- **A sprite which writes its depth (a cutout) reports no motion of its own**: the `ParticlesEmitter` constructor builds its
  `RenderableInstance::Multiple` with no flag, and the instance-locations `Multiple::Multiple()` constructor excludes the sprites from the motion
  history (`EnableInstanceMotionHistory && !isSprite()`). A moving particle is reprojected as if it stood still: light and dark dots in the
  rings and faint arcs above them, seen on an Apple M6 and an RTX 3500 Ada in `light-and-shadow-debug particles=cutout` (2026-12-27; not tried
  with the TAA off).
- **A translucent surface overwrites the velocity and the depth of what is behind it** (`SceneRendering::onGraphicsPipelineConfiguration()`: the
  G-buffer attachments of a translucent material get `blendEnable = VK_FALSE`). The opaque surface seen through it loses its own motion and depth.

And one limit of the clouds: **a cloud entity which moves by itself** is not covered, only the camera's motion is known.

## What remains

1. Measure first: the camera parked, then moving, `temporalCapture` on a paused scene (the method and the numbers: run
   `2026-12-28-rtx-3070-ti-smear-of-what-is-no-polygon`). The cutout particles with the TAA on and off; a translucent pane over a moving object.
2. The known answers, to present to the owner with the measurements:
   - the cutout particles: a real per-particle previous position (the emitter knows it), or the clip of the reactive mask;
   - the translucents: do not write velocity / depth at all (keep the opaque surface's), `Material::Interface::writesGeometryBuffer()`, and a request
     in the reactive mask for their own colour (`Effects/Shared/ReactiveMaskGLSL.hpp`: three bands). `StandardResource` has neither yet.

## ⚠️ Traps

- An all-or-nothing cut (no TAA outside the polygons) shows the jitter of the picture where it is cut, and takes the anti-aliasing from the
  polygons seen THROUGH a smoke or a ray. A request is in step with what the content adds to the pixel, and 0 where it is invisible.
- Do not lower the history everywhere to hide it (`TemporalAA/Alpha`): the still polygons shimmer again.
- A glass at rest must keep its anti-aliasing: a blended surface that does not move needs no mask.
- Not the green of the reactive mask for what only adds light: any share of coverage takes the sprite out of the screen-space reflections.
- Check the velocity SOURCE before the resolve: every trail fixed in September 2026 was a source reporting a wrong or missing previous
  position (the skinned pose per logic tick, the FFT ocean). Engine TAA resolve doc, § Trails under motion.
- `temporalCapture` renders at ~290 fps: projet-alpha `docs/temporal-stability-measurement.md` § 1e.

## References

- `docs/subsystems/graphics/13-12-post-processing-effects/06-the-taa-resolve-the-history-is-rejected-by-depth-never-by-co.md`
- `docs/todo/temporal-upscalers-fsr-xess-dlss.md` (an upscaler needs the same fix, or a reactive mask).
