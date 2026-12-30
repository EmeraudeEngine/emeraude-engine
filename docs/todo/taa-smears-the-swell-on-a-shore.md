---
id: taa-smears-the-swell-on-a-shore
title: The temporal anti-aliasing smears the swell where it meets a shore
status: open
priority: high
scope: Graphics/Effects (TAA resolve), Graphics/Renderable/OceanResource, Graphics/Geometry/OceanSurface
opened: 2026-12-29
tags: [water, ocean, taa, defect, temporal]
---

# The temporal anti-aliasing smears the swell where it meets a shore

## Why

Owner, 2026-12-29, looking at the wet shore of the testbed's `terrain` (default wind, an exposed shore, the eye two
metres above the sand): *"la houle bave sur le rivage ce qui m'empêche de bien voir, il faut désactiver le TAA pour
bien le voir"*, then, once `PostProcess.disable("TemporalAA")` was sent to that instance: *"Effectivement sans le TAA,
on voit beaucoup mieux l'effet"*. The line where the moving water meets the sand leaves a trail with the temporal
anti-aliasing on, wide enough to hide the wet sand a wave uncovers.

Unreal Engine 5 (its water writes a velocity for the surface, and its temporal resolve clips the history to the
neighbourhood) and Unity HDRP (the water surface writes motion vectors since 2022.2) both draw a waterline without a
trail: with the trail the engine is BELOW the reference.

## What remains

- Reproduce and measure: `terrain`, `day-duration=100000,start-phase=12,forest=false`, free fly, the body at
  (794.29, 204.00, 1763.57) looking at (803.54, 201.92, 1762.83); `temporalCapture(N)` with the temporal
  anti-aliasing on, against the same with the concept switched off. Nothing was measured: the two lines above are the
  owner's eye.
- **A reproduction which does not need the eye** (Windows run of 2026-12-30,
  `docs/rundb/2026-12-30-multi-wetness-ocean-gait-validation-on-windows.md`): at a LOW frame rate the trail becomes
  hard white stripes of foam on the wet sand, one per position of the waterline, up to about 100 pixels wide at
  1280 × 720. `Core/Video/FrameRateLimit = 12` in a settings copy, the pose above, four captures 2 to 3 s apart:
  stripes in 4 of 4 with the temporal anti-aliasing on (an NVIDIA device, ray-traced lane, 12.6 frames per second),
  in 3 of 4 on an Intel integrated device at 8 frames per second (screen-space lane); none in 4 after
  `PostProcess.disable("TemporalAA")` on the same instances; no stripe at 128 frames per second, a soft smear in 1
  of 4. So neither the driver nor the lane: the history, and the distance the waterline covers between two frames.
  Not checked: whether the stripes were there before the wetness lot; Linux and macOS at that frame rate.
- **At a full frame rate the trail is also a COMB of thin upright lines** on the sand, just above the foam, coming
  and going with the waves (2026-12-30). First seen on macOS (an Apple M6, the screen-space lane, the pose above:
  clear in about half of a burst of ten pictures, and already in a picture of the wetness lot), taken there for the
  thin sheet of water and the sand fighting for depth. Looked for on Linux the same day (RTX 3070 Ti, the
  ray-traced lane, window-less 1280 × 720, validation layer on, 0 VUID, `start-phase=25,forest=false,clouds=false`,
  ten pictures 0.7 s apart, another instance open on the machine): the comb in 2 of 10 pictures with the temporal
  anti-aliasing on, in 0 of 10 after `PostProcess.disable("TemporalAA")` in a second launch, the edge of the foam
  clean in every one. So it is this defect and not the depth: one launch a side, read by eye, no count of pixels.
- Name the culprit before any remedy (one remedy per culprit, as for the clouds, the sun's rays and the sprites:
  `particles-and-translucents-report-no-motion`). The candidates, none checked:
  - the motion the ocean's surface writes (`Geometry::OceanSurface::PreviousPositionVariable`) where the surface
    crosses the ground: a pixel which was water and is sand has no history of its own;
  - the shore foam and the fade of the water over a shallow ground, which change a pixel's colour without any motion;
  - the wetness of the ground (graphics doc 63 § The wetness which follows the waves): the sheet a wave leaves
    changes the roughness and the normal of a STILL ground from one frame to the next, and nothing tells the resolve
    (`Surface::reactive` is not written by the layered material);
  - the caustics on the shallow ground.
- The fix, then the same pose on macOS and Windows.

## ⚠️ Traps

- The wetness lot was judged by the owner with the temporal anti-aliasing OFF on that instance: its look with the
  anti-aliasing on is the one of this defect.
- A wave is a random surface: compare several captures a pose, never one.

## References

- `docs/todo/particles-and-translucents-report-no-motion.md` (the family, and what was done for it on 2026-12-28).
- `docs/todo/wetness-modifier-of-the-layered-material.md`, graphics doc `63-layered-materials.md`.
