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
normals as one smooth sheet (graphics topic 24-15e § *The light of an imposter*). Across the switch at 250 m the ratio went from 1.24 to
0.97 - 0.98.

## What remains

- **The hue of the `Colonized` species**: 5 to 15 % redder as an imposter. Its atlas holds bark on 45 % of its covered texels, a tree seen as a mesh at the
  same distance shows less of it. Which side is right against the finest level is not established.
- **Per species, sun high and low**: at the switch distance, same pose, pinned exposure, frozen wind (`Scene::setVegetationWind(dir, 0, 0)`), mesh and
  imposter compared for each species (mean luminance and per-channel distribution). Only a mixed forest at noon was measured.
- **The far trees** (beyond 2 km): 0.71 to 0.80, not settled, the meshes are no reference there (item `reversed-z-depth`).

## References

- Graphics § 15e, "Traps of the imposter bake" (`docs/subsystems/graphics/24-15e-octahedral-imposters-the-last-rung-of-a-tree.md`).
