---
id: ssao-ground-truth-horizon-based
title: Replace the hemisphere SSAO with a horizon-based ground-truth AO (GTAO), view-robust at grazing angles
status: parked
priority: unranked
scope: Graphics/Effects/Lighting/SSAO
opened: 2026-10-27
tags: [ssao, gtao, screen-space, ambient-occlusion]
---

# Replace the hemisphere SSAO with a horizon-based ground-truth AO (GTAO), view-robust at grazing angles

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

Owner decision 2026-10-27, after the SSAO sea fix (`docs/caution-points.md` § "SSAO darkened the open sea"): the current SSAO is a normal-oriented hemisphere
of point samples tested against the depth buffer (Crytek-style, `SSAO.cpp`). At grazing angles it counts the relief in
FRONT of a sample (wave crests, terrain bumps) as occluders: the open sea took ~11 % of darkening where RTAO measures
none — answered for water by `setAOResponse(0)`, not for terrain or any bumpy surface seen from afar. Ground-truth
ambient occlusion integrates the visible horizon angles per slice with the cosine weighting of the true AO integral and
a thickness heuristic; it is the screen-space state of the art (UE, HDRP, Call of Duty).

## What exists already (read 2026-12-20, engine acc5102a)

The engine already runs a GTAO horizon search, for the SKY, not for the AO slot: SSGI's sky-visibility pass
(`src/Graphics/Effects/Lighting/SSGI.cpp`, the comment above its horizon pass). It cites the same paper and takes Intel
XeGTAO (MIT) as its implementation reference ("the slice integral, the arc formula and the bent-normal integrals below
are transcribed from it"). Per pixel it walks N slices on both sides through `ViewReconstructionGLSL`, integrates the arc
between the two horizons against the normal's cosine lobe (the visibility V) and takes the arc's mean direction (the
bent normal); the trace pass scales the irradiance cubemap sampled along the bent normal by V. Its settings are the
`Core/Graphics/PostProcessing/IndirectDiffuse/ScreenSpace/SkyVisibility*` keys (`SettingKeys.hpp`: `Enabled`,
`Radius` 16, `SliceCount` 3, `StepCount` 6, `FalloffRange` 0.2); its documentation and acceptance table are in
`docs/subsystems/graphics/13-12-post-processing-effects/18-the-screen-space-sky-visibility-the-gtao-horizon-search-that.md`
Since 2026-12-24 an open plane reads V = 1 there from every view (same document, the section on the
invariant): the sea and the bumpy ground of this item are that case. It is a starting point for the work below; how much
of it an AO effect shares is not decided.

## What remains

- Implement GTAO (Jimenez, Wu, Pesce, Jarabo, "Practical Real-Time Strategies for Accurate Indirect Occlusion",
  SIGGRAPH 2016 course; XeGTAO, Intel, MIT licence — compatible with LGPLv3, cite at the point of use): slices from the
  shared interleaved gradient noise, the horizon search in view space through `ViewReconstructionGLSL`, the
  depth-precision bias already in SSAO (`depthStepMetres()`), the multi-bounce approximation, optional bent normal
  (item `specular-occlusion-from-the-bent-normal`).
- Decide with the owner: replace SSAO or add GTAO as a second screen-space AO effect in the `AmbientOcclusion` slot.
- Proof: same frames, SSAO / GTAO / RTAO / off, on `water-world` (open sea, with `setAOResponse(1)` for the test),
  `relief`, `sponza`; cost on the three OS; 0 `VUID-`.

## References

- J. Jimenez, X. Wu, A. Pesce, A. Jarabo, "Practical Real-Time Strategies for Accurate Indirect Occlusion", SIGGRAPH 2016.
- Intel XeGTAO, https://github.com/GameTechDev/XeGTAO (MIT).
- `docs/caution-points.md` § "SSAO darkened the open sea".
