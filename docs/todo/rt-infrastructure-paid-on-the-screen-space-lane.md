---
id: rt-infrastructure-paid-on-the-screen-space-lane
title: Under the lane "Auto", the screen-space lane still pays the TLAS build, the probe refresh and the ray-tracing structures
status: open
priority: medium
scope: Graphics/Renderer, Graphics/RayTracing, Graphics/PostProcessStack
opened: 2026-12-01
tags: [ray-tracing, lighting-lanes, gpu-memory, performance, measurement]
needs: [ray-tracing]
---

# Under the lane "Auto", the screen-space lane still pays the TLAS build, the probe refresh and the ray-tracing structures

## Why

Measured on 2026-12-01 (Release, RTX 3070 Ti, 1280 × 720 window-less; run file
`docs/rundb/2026-12-01-rtx-3070-ti-lighting-lanes-cost.md`, plan `docs/schemas/lighting-lanes.html`): in a session
launched with `Core/Graphics/PostProcessing/LightingLane = "Auto"`, selecting the screen-space lane live
(`setLightingMode("ScreenSpace")` or `select()` per slot) leaves every ray-traced occupant without work, but the
renderer still:

- rebuilds the TLAS every frame (`Renderer::renderFrameWithInternal()`, zone `TLASBuild`, through
  `SceneMetaData::recordTLASBuild()`): 0.04 to 1.34 ms per frame (the tile city; 1.74 in its first window measured);
- refreshes the irradiance probe volume every frame (`Renderer::recordIrradianceProbeUpdate()`, zone
  `IrradianceProbes`): 0.27 to 0.77 ms per frame;
- keeps every BLAS and the probe volume resident: `RayTracing` + `Probe` families 863 MiB on sponza (against 1.2 MiB
  in a session launched `ScreenSpace`), 292 MiB on city, 225 MiB on forest, 141 MiB on light-and-shadow-debug.

Together 0.38 to 1.95 ms per frame for no reader. Nothing outside the four ray-traced occupants and the probe volume
uses ray queries (checked in the code on 2026-12-01), so while no traced occupant is effective, the work is wasted.

It is not a defect: the residency is session-constant ON PURPOSE (a geometry builds its BLAS at load, so the traced
lane can only come back live if the structures stay; graphics doc 13-12 § *Two LANES per lighting concept*). The
question is whether the PER-FRAME part (TLAS rebuild, probe refresh) should follow the effective lane.

## What remains

An owner decision, then the work:

1. **Skip the per-frame work while no traced occupant is effective**: the TLAS build and the probe refresh gated on
   "some effective occupant requires ray tracing" (the stack knows it after `syncSlotSelection()`). Keeps the BLAS
   (the lane can come back live); saves the 0.38 to 1.95 ms. ⚠️ A switch back then traces against a TLAS one or more
   frames old and probes that were not refreshed: the 120-frame grace (`FallbackGraceFrames`) and the temporal
   histories must absorb it — measure the first frames after a switch.
2. **Also release the structures** on a long screen-space stretch: frees the memory, but the lane can no longer come
   back without rebuilding every BLAS — close to a relaunch.
3. **Leave it as is** and document `ScreenSpace` as the launch choice of a session that will not trace.

Whatever is chosen: the plan's `COSTS` and its note, graphics doc 13-12 § *Two LANES*, this item deleted.

## ⚠️ Traps

- `FrameCapabilities::rayTracing` (does the scene hold a created structure) must not become "is the lane selected":
  the fallback relies on it to tell "cannot trace yet" from "cannot trace".
- Other TLAS readers must be checked again before gating it (reflection probes, shadows, a future effect): on
  2026-12-01 there were none.
- Item `rt-allocations-every-frame` (the TLAS build's three allocations per frame) is the same site: fixing that one
  does not remove the build's GPU time.

## References

- `src/Graphics/Renderer.cpp` (`Renderer::renderFrameWithInternal()`, `Renderer::recordIrradianceProbeUpdate()`),
  `src/Graphics/PostProcessStack.cpp` (`installLightingFamily()`, `syncSlotSelection()`, `canOccupantRun()`).
- `docs/schemas/lighting-lanes.html` (views *What it costs*, *Open points*), `docs/rundb/2026-12-01-rtx-3070-ti-lighting-lanes-cost.md`.
