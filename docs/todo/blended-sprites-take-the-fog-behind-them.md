---
id: blended-sprites-take-the-fog-behind-them
title: A smoke of sprites takes the fog of what stands behind it, and is cut along its silhouette
status: open
priority: high
scope: Saphir/Generator/SceneRendering, Graphics/Effects/Atmosphere (VolumetricScattering, AtmosphericFog), Graphics/Renderer (reactive mask)
opened: 2026-12-27
tags: [particles, sprite, smoke, fog]
---

# A smoke of sprites takes the fog of what stands behind it, and is cut along its silhouette

## Why

`light-and-shadow-debug particles=smoke`, the pose of the start: the smoke is bright before the brick box, dark right beside it, with a straight edge along the box and a dark band at the horizon. Found on an RTX 3500 Ada
(run `2026-12-27-rtx-3500-ada-live-dust-and-lit-smoke`), seen since on the pictures of the RTX 3070 Ti, both lanes, and on an Apple M6. Switching the `Fog` slot off removes it; the other slots change nothing.

A blended sprite writes no depth, and the fog, which runs after it, reads the depth: it lays on the smoke the air of the whole ray, to the surface behind. The same defect as the volumes had before graphics doc 54. Not made by the
lit smoke of 2026-12-27: the fog was not changed there and such a sprite never wrote a depth (read in the code, no older build compared). An unlit smoke has it too.

Only a scene with an occupant of the `Fog` slot shows it: `light-and-shadow-debug` alone among the demos of the testbed.

## What remains

**The owner chose 3 on 2026-12-27**: each particle takes the fog at its own distance, as in the two other engines. Not to be asked again; 1 and 2 are kept here for what they were.

1. **The sprite tells how far it stands**, beside how much it covers: a third channel of the reactive mask, the distance weighted by the coverage. The fog then mixes, by the share covered, the air to the smoke and the air to the
   surface. The mask goes from 2 to 4 bytes per pixel (R8G8 → R8G8B8A8: no 3-byte format to draw in), held twice: 8 MB at 1920 × 1080. One distance per pixel, as for the volumes.
2. The fog leaves the covered share alone: no memory, but a far smoke stands out of the mist.
3. The sprites are drawn after the fog and compute their own: the marched fog at each particle, or a 3D grid of fog.

Unreal Engine 5 fogs each translucent at its own depth, by its height fog in the shader and by its 3D grid of volumetric fog; Unity HDRP too. 1 is right for one smoke per pixel, 3 with a grid is their level where several overlap.

## The way proposed for 3 (read from the code on 2026-12-27, nothing written yet, waits for the owner's go)

**What a particle reads: a 3D grid of fog.** A compute pass, before the scene pass and after the shadow maps, cuts the view of the camera in 160 × 90 × 64 cells, reads the density of the `AtmosphericMedium` and the cascaded shadow
map once per cell, and adds up from the camera: the light of the air and what it lets through, up to each cell. A sprite reads one cell, at its own distance. `StorageTexture3D` exists since the haze of the physical sky, and the
shadow of the smoke already hands a bindless 3D texture to every material (`SmokeShadow`, `Scene::prepareSmokeShadow()`): the same way serves. It is Unreal Engine 5's and Unity HDRP's technique (Wronski 2014, Hillaire 2015).

**How the fog of the end leaves the smoke alone, without a new order of the passes.** A pixel holds `C = P + (1 − a) · S`: `P` the light of the sprites, each with its own fog and its own opacity, `a` what they cover, `S` the surface.
The picture wanted is `P + (1 − a) · (S · T + L)`, `T` and `L` the air to the surface. That is

`C · T + P · (1 − T) + (1 − a) · L`

so the fog needs `P` beside `a`, which the green of the reactive mask already gives. `P` is one more attachment of the scene target (the 7th colour of 8), blended as the colour is, asked for only by a stack whose fog reads it. No division,
no subtraction, exact whatever the number of particles. An additive sprite (a flame) has `a = 0` and its light in `P`: right too.

- The haze of the physical sky (`AerialPerspective`) has the same defect before a far mountain and takes the same formula; its grid exists.
- The closed-form fog (`AtmosphericFog`) fills the same grid by its formula: a sprite knows one way to read.
- A glass drawn over a smoke clears `P` and `a` there: that pixel takes the fog at the glass, as today.
- The surfaces keep the march per pixel, sharper than a grid.
- Later, not in this lot: the volumes read the grid at each step of their march, which removes the first known gap of graphics doc 54 (one distance per pixel).

Cost, computed and not measured: the grid 7.4 MB (RGBA16F), `P` 8.3 MB at 1920 × 1080 (B10G11R11), twice if the chain keeps a copy; 0.9 million readings of the shadow map for the grid, against 29 million for the march of today at
1280 × 720 (0.31 ms on an RTX 3070 Ti). Nothing in a scene without fog.

## ⚠️ Traps

- A pixel holds the smoke and the surface already mixed: the fog cannot separate their light. Mixing the two airs by the coverage is exact at 0 and 1, close between them.
- The blend of the mask is one for its three colour channels: a premultiplied distance goes through `ONE`, `ONE_MINUS_SRC_COLOR` only if each channel has its own coverage; the factor must be the coverage, in the alpha.
- The red channel is written by the beams, by the sun's resolve and by the invalid history: their masks must stay on the red alone.

## References

Graphics docs 54 (the volumes in the fog) and 57 (the blended sprites). `SceneRendering::writesCoverage()`, `VolumetricScattering`, `AtmosphericFog`, `Effects/Shared/MediaLayerGLSL.hpp`.
