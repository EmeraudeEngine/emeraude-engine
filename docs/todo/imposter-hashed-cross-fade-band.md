---
id: imposter-hashed-cross-fade-band
title: Octahedral imposters — a hashed cross-fade band instead of the hard switch at 150 m
status: open
priority: medium
scope: Graphics (StandardResource imposter mode, mesh materials, RenderableInstance draw-distance range)
opened: 2026-09-21
tags: [vegetation, lod, imposter]
---

# Octahedral imposters — a hashed cross-fade band instead of the hard switch

## Why

Owner decision 8 (2026-09-23, graphics § 15e): the mesh → imposter switch happens at a distance in metres with a HASHED
cross-fade band (reusing the hashed alpha test), not a hard cut. Today the switch is a hard cut per cell, at 150 m in `terrain`, `city` and `citadel` (`terrain`: 250 m until 2026-12-25).

What the cut shows on `terrain` since the light of both sides agrees and the switch came closer: from above (460 m) nothing any more; from 330 m a line
of hue on the slopes, the pictures smoother and more olive than the meshes, on the `Colonized` trees most. A band would spread that line; it does not change
the hue (item `imposter-lighting-validation-against-mesh`). Unreal Engine 5 dithers this transition (*Dithered LOD Transition*) and Unity cross-fades it
(*LOD Group*, Cross Fade): the hard cut is below both.

## What remains

- A per-draw fade factor, computed from the cell distance and the band, read by BOTH the mesh materials and the
  imposter (hashed discard, complementary on each side), in the colour passes AND the shadow passes (an imposter casts its shadow since 2026-12-25).
- Proof: no popping across the band on `terrain` in motion, pinned exposure, frozen wind; 0 VUID.

## References

- Graphics § 15e (`docs/subsystems/graphics/24-15e-octahedral-imposters-the-last-rung-of-a-tree.md`).
