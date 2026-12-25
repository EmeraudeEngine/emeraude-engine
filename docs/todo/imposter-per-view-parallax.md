---
id: imposter-per-view-parallax
title: Octahedral imposters — per-view parallax (depth in the atlas) against ghosting when the eye turns
status: open
priority: medium
scope: Graphics (ImposterAtlas, imposter bake, imposter material mode)
opened: 2026-09-21
tags: [vegetation, lod, imposter]
---

# Octahedral imposters — per-view parallax

## Why

The colour pass does not use the depth of the atlas, so the three blended views are combined without per-view parallax: a mild ghosting when the
eye turns fast around a near imposter (graphics § 15e).

## What remains

- The depth is there since 2026-12-25 (`w` of the normal texture, `ImposterAtlas::depthRange()`, read by the shadow pass): apply Brucks' ray–plane
  step per view before the three samples.
- Measure the cost (the depth has to be read before the coordinates are known: one more fetch per view) and the ghosting before/after on `terrain`.

## References

- R. Brucks, *Octahedral Impostors* (Unreal) — the per-view parallax step.
- Graphics § 15e (`docs/subsystems/graphics/24-15e-octahedral-imposters-the-last-rung-of-a-tree.md`).
