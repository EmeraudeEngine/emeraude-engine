---
id: terrain-beyond-memory
title: A terrain larger than the memory (150 km a side) — heights produced by tiles, positions that stay precise far from the origin
status: parked
priority: unranked
scope: Graphics/Renderable/TerrainResource, Graphics/Geometry/CDLODTerrainResource, Scenes (ground level, positions), Physics
opened: 2026-12-27
tags: [terrain, streaming, precision, large-world]
---

# A terrain larger than the memory (150 km a side) — heights produced by tiles, positions that stay precise far from the origin

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

Discussion with the owner, 2026-12-27, from a video of a 150 × 150 km Unity terrain ("Unity terrain didn't work, so I built my own",
Garliot Games, 2026-06-11). The drawing method is not what limits the engine: the CDLOD over a height clipmap already covers its
whole grid with rings around the camera. What limits it is the source of the heights and the precision of the positions.

The whole grid is a `Grid< float >` in RAM, shared by the drawing, the physics and the ray-tracing proxy (`m_source`). `terrain`
is 16 km at 1 m: 1.07 GB. For 150 km:

| Cell | Heights, 16 bits | Heights, `float` (today) |
|---|---|---|
| 1 m | 45 GB | 90 GB |
| 10 m | 450 MB | 900 MB |

The game of the video announces worlds up to 60 000 km², "procedurally generated" (its store page). How it holds its heights is
not known: neither the video nor its subtitles could be read.

## What remains

**To decide with the owner first**: the use (flight, exploration on foot, or both), which decides the cell size.

1. **A producer of height tiles**: a tile comes from a file or from a generator, and feeds the clip levels, the physics and the
   ray-tracing proxy. The clipmap already re-centres by strips, so its GPU side fits; its CPU side reads the whole grid.
   - With a generator nothing is stored. Rivers and erosion need a global computation: a coarse map of the whole world first,
     then the detail tile by tile.
   - The same tile must give the same heights on the three OS (`Base::PortableRandom`, `Base::Math`).
2. **The coarse levels**: today the pyramid and the per-node height ranges are computed from the whole grid at load. They must
   come from the coarse map, with ranges that stay conservative, or the culling removes visible ground.
3. **The positions**: at 75 km from the origin a `float` steps by 7.8 mm (0.5 mm at 8 km), visible on the camera and the physics.
   Compare a rendering relative to the camera, a shifted origin, and `double` positions on the logic side. If the owner takes it
   up on its own, it becomes its own item.
4. **The near detail** when the cell is wide: a procedural relief added to the heights, the physics included, or the wheels and
   the feet do not stand on the picture.
5. **The curvature of the Earth**: at 75 km the ground has dropped by about 440 m (d² / 2R). To draw or to leave out: the owner's
   decision.

References to equal: Unreal Engine 5 (World Partition for the streaming, Large World Coordinates in `double`), Unity HDRP
(camera-relative rendering).

## ⚠️ Traps

- A body can stand where no tile is loaded: the physics needs an explicit answer there, never a height of zero.
- A teleport asks for every clip level at once (`terrain-cdlod-heightmap-clipmap`, § Traps).
- The depth buffer holds at that view distance since it is reversed (graphics doc `60-the-reversed-depth-of-the-views.md`); the world positions do not: a 32-bit float is rounded to 1 mm at 10 km.

## References

- `terrain-pack-vertex-and-height-data`: the same source grid at 16 bits, half the memory, without tiles.
- `docs/subsystems/graphics/17-15b-postprocessstack-race-condition.md` § Adaptive geometries.
- F. Losasso, H. Hoppe, "Geometry Clipmaps", SIGGRAPH 2004.
- The video: https://www.youtube.com/watch?v=w9T5L4FjiG0
