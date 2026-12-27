---
id: terrain-lod-by-pixel-error
title: The terrain's level of detail follows the distance alone — take the error on the screen into account
status: open
priority: unranked
scope: Graphics/Geometry/CDLODTerrainResource, Graphics/Geometry/HeightfieldSurface
opened: 2026-12-27
tags: [terrain, cdlod, lod, performance]
---

# The terrain's level of detail follows the distance alone — take the error on the screen into account

## Why

The CDLOD chooses the level of a node from its distance to the camera: `detailDistance` (384 m) for the finest level, doubled at
each next one. A flat plain gets as many triangles as a ridge at the same distance, and neither the resolution nor the field of view
changes the choice. Unity's built-in terrain uses an error in pixels, and so does Hollow-TerrainSystem (MIT, Unity), the project
behind the video that started this discussion with the owner (2026-12-27).

## What remains

1. **Measure first** on `terrain` (Release, machine at rest, pinned pose): nodes and triangles per frame, CPU time of the selection
   and of the draws, GPU time of the terrain. Nothing here is worth writing if the terrain's geometry costs little.
2. Measure the error of each level against the finest one, per node: it says how many triangles a pixel error would save.
3. Choose with the owner, from the gentlest to the deepest change:
   - the ring distances derived from the resolution, the field of view and one error for the whole terrain;
   - a coarser level allowed per region where the ground is flat;
   - an error per node, as Unity.

The same measurement answers two neighbour questions, noted here so that they are not lost: drawing the nodes in one instanced or
indirect draw (today one draw and one push constant per node), and selecting them on the GPU.

## ⚠️ Traps

- **The geomorph depends on the distance**: two neighbours meet without a seam because both morph from the same distance. A level
  chosen per node breaks that, and needs another way to close the seams (Hollow stitches the vertices, and not yet between tiles).
- The shadow maps select with the MAIN camera's position, so that the caster is the mesh of the receiver: the error must be the main
  view's in every pass.
- `detailDistance` is clamped so that a node stays inside its clip level: a longer distance must keep that guarantee.

## References

- F. Strugar, "Continuous Distance-Dependent Level of Detail for Rendering Heightmaps", JGT 2009.
- Hollow-TerrainSystem: https://github.com/SanielX/Hollow-TerrainSystem (its README; the code was not read).
- "Terrain Rendering in Far Cry 5", GDC 2018 (a terrain driven by the GPU).
- `terrain-cdlod-heightmap-clipmap`, `docs/subsystems/graphics/17-15b-postprocessstack-race-condition.md` § Adaptive geometries.
