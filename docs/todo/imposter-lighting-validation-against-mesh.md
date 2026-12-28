---
id: imposter-lighting-validation-against-mesh
title: Octahedral imposters — validate the imposter lighting against the mesh at the switch distance
status: open
priority: medium
scope: Graphics (imposter material mode, ImposterAtlas normals)
opened: 2026-09-21
tags: [vegetation, lod, imposter, validation]
---

# Octahedral imposters — validate the imposter lighting against the mesh

## Why

The atlas geometry and coverage are validated, and since 2026-12-25 the light of the imposters is compared with the meshes they replace
([the run](../rundb/2026-12-25-rtx-3070-ti-imposter-light-from-the-spread-of-its-normals.md), `terrain`, sun at noon). Two causes of the former gap are fixed:
the MESHES counted the sun up to 5 times (`docs/caution-points.md` § *the light passes had a depth margin*), and the imposters lit the average of their
normals as one smooth sheet (graphics topic 24-15e § *The light of an imposter*). Since they cast their shadow too, the ratio right behind the
switch is 0.98 to 1.04 ([the run](../rundb/2026-12-25-rtx-3070-ti-imposter-shadows-and-switch-distance.md)).

## What remains

- **The woods seen from 460 m are 7 % darker as pictures than as meshes**, right behind the switch (right from 330 m). They are lit after the filter since
  2026-12-25 and their bark is coarser than their leaves (graphics topic 24-15e), which settled the lost contrast and the red hue of the `Colonized` species
  ([the run](../rundb/2026-12-25-rtx-3070-ti-imposter-lit-after-the-filter.md)); the light was 6 % too low before. Cause not looked for.
- **The conifers between 150 and 250 m**: 12 % less light as imposters than as meshes, on a slope in the shade. The level 3 meshes are brighter still, so
  the pictures are the dark side; cause not looked for.
- **Per species, sun high and low**: at the switch distance, same pose, pinned exposure, frozen wind (`Scene::setVegetationWind(dir, 0, 0)`), mesh and
  imposter compared for each species (mean luminance and per-channel distribution). Only a mixed forest at noon was measured.
- **The far trees** (beyond 2 km): 0.71 to 0.80, not settled: the meshes were no reference there, a forward light reached them several times.
  To measure again: the depth is reversed since 2026-12-27 (graphics doc `60-the-reversed-depth-of-the-views.md`).

## References

- Graphics § 15e, "Traps of the imposter bake" (`docs/subsystems/graphics/24-15e-octahedral-imposters-the-last-rung-of-a-tree.md`).
