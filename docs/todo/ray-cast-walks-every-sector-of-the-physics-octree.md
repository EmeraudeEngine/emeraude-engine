---
id: ray-cast-walks-every-sector-of-the-physics-octree
title: A ray cast walks every sector of the physics octree
status: open
priority: unranked
scope: Scenes/Scene.physics
opened: 2026-12-30
tags: [physics, ray-cast, octree, performance]
---

# A ray cast walks every sector of the physics octree

## Why

`Scene::castRay()` gathers what a ray may meet with `rayCandidates()` (`src/Scenes/Scene.physics.cpp`), which calls
`OctreeSector::forEachSector()`: EVERY sector of the physics octree is visited and every collidable entity's box is
computed and tested against the ray's box, whatever the ray's length. The result is a `std::vector` of
`RayCandidate` (a `shared_ptr`, a frame, a box) allocated per ray.

The cost of a ray therefore grows with the scene, not with what lies along it. Measured on 2026-12-30 with the
foot placement lot (Release, no validation layer, a quiet machine, two launches, the two ways alternated inside
each launch; the numbers are recorded in that lot's run file of `docs/rundb/`, to be named here once it is
integrated):

| Scene | `castRay()`, a vertical ray of about 1 m | `Scene::groundUnder()` of that lot, per point (six points a call) |
|---|---|---|
| The testbed's `city`, `revenants=64` | 8.3 to 8.5 µs | 1.3 µs |
| The testbed's `animation-debug` (a small scene) | 6.4 to 6.6 µs | 1.1 to 1.2 µs |

A character's feet, a weapon, a camera boom and a vehicle's wheels cast several rays a cycle each.

Unreal Engine 5 (Chaos: a bounding-volume hierarchy for its scene queries, batched traces) and Unity (PhysX: a
pruning structure, `RaycastCommand` for batches) walk only the nodes a ray crosses. Ours is **below both** for a
scene of many bodies.

`Scene::groundUnder()` (written on 2026-12-30 with the foot placement lot, ⚠️ not integrated into `develop` when
this item was opened) gathers its candidates once for several places with
`OctreeSector::forTouchedSector()`: the walk a ray needs already exists.

## What remains

1. Complete the measurement: the time of one `castRay()` by ray length (1 m is measured; 30 m, 300 m), recorded in
   `docs/rundb/`.
2. Gather the candidates through `forTouchedSector()` with the ray's box (or a walk along the ray for a long one,
   whose box covers most of the scene when it is diagonal), and compare the hits ray by ray with the present walk
   before removing it.
3. The allocation per ray: a candidate list kept by the caller, or a visitor which meets the candidates in the walk
   itself (Allocatus Reduxus).
4. A design choice goes to the owner before the code: the walk (box, or stepping along the ray), and whether
   `castRay()` keeps one entry or gains a batched one.

## ⚠️ Traps

- An entity larger than a leaf is held by an ancestor sector: an empty sector does not prove an empty subtree
  (`OctreeSector`'s own note on `walkSectors()` / `forTouchedSector()`). The walk must read the owned elements of
  every sector it crosses, not only the leaves.
- The physics octree's lock is held during the whole cast: the frame and the box of a candidate must not be read
  after it is released.
- The ray's box is widened by `RayBoxMargin`: a shape met by its surface, not its centre, must stay a candidate.

## References

- `src/Scenes/Scene.physics.cpp`: `rayCandidates()`, `Scene::castRay()`; `Scene::groundUnder()` once the foot placement lot is integrated.
- `src/Scenes/OctreeSector.hpp`: `forEachSector()`, `forTouchedSector()`.
- Item `ray-types-have-no-visibility-mask`.
