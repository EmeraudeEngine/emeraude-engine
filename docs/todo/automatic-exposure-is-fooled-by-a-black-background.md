---
id: automatic-exposure-is-fooled-by-a-black-background
title: The automatic exposure is fooled by a black background, what is lit is white
status: open
priority: high
scope: Graphics/Effects/Camera/ToneMapping (the metering)
opened: 2026-12-31
tags: [auto-exposure, tone-mapping, metering, defect]
---

# The automatic exposure is fooled by a black background, what is lit is white

## Why

The meter averages the logarithm of the luminance of the WHOLE frame, floored at 1e-4 nits (`LuminanceExtractFragmentShader`). A scene without a sky has a background of 0: each of its pixels counts for seven orders of magnitude below the ground.
Run `2026-12-31-rtx-3070-ti-new-camera-with-hdr`: a ground under 5000 lx on a little more than half of the frame, no sky, is white (255) on 94 % of the lower half, and right (134) at f/8, 1/125 s, ISO 100. The meter
reads 0.156 nits there and asks for ISO 12 800 at 1/60 s, its last resort.

The model viewer met it first and pins its exposure for that reason (`docs/subsystems/scenes/02-scenes-specific-rules.md`, "Never rely on auto-exposure in a viewer"). `createScene()` without a sky is in the same case, as any interior open on nothing.

Unreal Engine 5 meters on a histogram and leaves out what is under its low percentile and above its high one (10 and 90 by default in
[`FCameraExposureSettings`](https://docs.unrealengine.com/5.0/en-US/PythonAPI/class/CameraExposureSettings.html)); Unity HDRP's automatic histogram
[discards what is outside its percentages](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.5/api/UnityEngine.Rendering.HighDefinition.Exposure.html). Ours has neither: below both.

## What remains

- The owner decides: a histogram with its two percentiles (what both engines do), or a pixel that nothing was drawn on does not count (the depth tells it; it does not help with a dark wall).
- The same shaders as item `metering-depends-on-the-render-resolution`: a histogram would close both. Take them together.
- Proof: the scene above at 134 or near it, the seven scenes of the photometric plan measured again.

## ⚠️ Traps

- A black background may fill more than any percentile: a percentile alone does not save a small object in the void.

## References

- `docs/schemas/photometric-chain.html`, view "Manual or auto".
