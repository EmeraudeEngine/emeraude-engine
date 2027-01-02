---
id: hard-dark-patches-on-terrain-relief-at-noon
title: Small hard dark patches on the relief of a terrain at noon, seen at a grazing angle on Windows
status: open
priority: high
scope: the shading of the relief drawn as geometry (src/Graphics/Material/LayeredResource.cpp, the PBR light pass)
opened: 2026-12-30
needs: [windows, nvidia, ray-tracing]
tags: [shadows, terrain, relief, artefact, defect]
---

# Small hard dark patches on the relief of a terrain at noon, seen at a grazing angle on Windows

## Why

On the relief of a terrain drawn as geometry, at a grazing angle at noon, small dark patches with a hard edge, a few pixels to about 20 wide,
are scattered from a few metres to the horizon, the texture still visible inside. Seen on an RTX 3500 Ada on 2026-12-30, not reproduced on Linux.

It was the third observation of the item on the low tilted tiles (closed 2027-01-01). Their cause, one map whose texel is too large for the
casters, is not enough here: `terrain` already has four cascades of 4096. No common cause is proven, nor excluded.

## How to see it

The testbed's `terrain` (`--demo-options day-duration=100000,start-phase=25,forest=false`), free fly, the eye 0.6 m over (22, -45) looking at the
ground at (40, -52): the right third of a 1280 x 720 picture (x 1000 to 1280, y 220 to 400), enlarged three or four times.

## What remains

- Ruled out, switched off one after the other (cumulative): the contact shadows, the ambient occlusion, the indirect diffuse, the reflections, the
  temporal anti-aliasing. Still there with `sun-shadows=classic`, and with `ground=mud` (a standard material). Not seen at `start-phase=8`.
- Ruled out on 2027-01-02: the shadow maps (`setShadowMapsEnabled(false)`: the same patches, at the same places). It is the shading of the relief.
- What the picture shows enlarged: the colour of the ground with a clean outline, without the pale sheen of the ground around it. A hypothesis, not tested: the specular term cut where the normal of the
  relief turns away from the eye or from the sun.
- Next: the relief off, and the engine of before the relief as geometry.

## References

- Runs `2026-12-30-multi-layered-relief-as-geometry-on-macos-and-windows` and `2027-01-02-rtx-3500-ada-scenes-released-and-cascades-validation`; `docs/shadow-mapping.md` § Per-cascade depth bias, § Normal-offset.
