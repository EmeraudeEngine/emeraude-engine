---
id: remove-active-edge-flags-from-triangle-mesh
title: Remove the stored active-edge flags of a triangle mesh — compute an edge's activity when asked, as the ground does
status: open
priority: unranked
scope: Physics/TriangleMeshCollisionModel (WorldSurroundings, fromShape), emeraude-base Math/Space3D/TriangleMesh (the flags, build)
opened: 2026-12-18
tags: [physics, collision, triangle-mesh, cleanup]
needs: [quiet-machine]
---

# Remove the stored active-edge flags of a triangle mesh — compute an edge's activity when asked, as the ground does

## Why

Owner decision 2026-12-18 ("the fast path"): the internal-edge rule
([`../subsystems/physics/21-internal-edges.md`](../subsystems/physics/21-internal-edges.md)) KEEPS a mesh's active-edge
flags — one byte per triangle, computed once when the mesh is built with `Physics::ActiveEdgeCosine` (cos 5°) — as a
fast path: an inactive edge answers without reading the triangle across. Removing them was set aside as this item.

Since that rule the flags no longer decide alone: on an active edge the cone of the two faces decides, and it reads
the neighbour anyway. The GROUND stores no flag: `Scenes::GridTriangleSurroundings::isEdgeActive()` computes the
activity when asked (emeraude-base `InternalEdge::isSharedEdgeActive()`), which only a contact on an edge or a corner
with a normal that is not the face's does.

Without the flags:
- one way of answering instead of two (a mesh as the ground);
- a mesh under a NON-UNIFORM scaling becomes right: the flags are those of the mesh's own space, and such a frame
  changes the angle between two faces (doc 21, § What a triangle answers about its surroundings);
- the threshold is the rule's, no longer a build parameter of each mesh (`TriangleMesh::build(…, activeEdgeCosine)`,
  `TriangleMeshCollisionModel::fromShape(…, activeEdgeCosine)`);
- one byte per triangle and the pass that computes them go.

The price: one neighbour read and a few dot products for each contact that is not a face contact. NOT measured.

Unreal Engine 5 / Unity: this is not a parity gain. Jolt's threshold is a build setting of its mesh shape
(`MeshShapeSettings::mActiveEdgeCosThresholdAngle`, cos 5°) and PhysX's capsule ↔ mesh path reads per-triangle
convex-edge flags: both KEEP flags. This item is a simplification, to do only if the measure shows it costs nothing.

## What remains

- [ ] Measure first (plan Ave Performus: an A/B, at least 5 % and outside the noise, the median of 5 runs or more):
  the logic thread on a scene of many bodies on meshes, the flag read against `isSharedEdgeActive()` in world space.
- [ ] If it is kept: `TriangleMeshCollisionModel::WorldSurroundings::isEdgeActive()` computes the activity from the
  neighbour's apex in world space (as `GridTriangleSurroundings` does); the base mesh's flags and the pass that fills
  them go; the `activeEdgeCosine` parameters of `build()` and `fromShape()` go — an API change: `/usr/bin/grep -rn`
  every caller in the cascade and downstream first (none passes it on 2026-12-18).
- [ ] Proof: the physics bench identical BY CYCLE (no bench mesh is scaled non-uniformly: nothing may change), and one
  new station on a non-uniformly scaled mesh, where the answer is expected to change — say which one is right.

## ⚠️ Traps

- The mesh's neighbour table and the fan walk STAY: the cone rule reads them on every active edge and corner.
- Two answers need no computation and must be kept as they are: a border is active, an edge shared by three triangles
  or more is never active (emeraude-base tests `ABorderEdgeTakesANormalThatLeavesItsTriangle`,
  `AnEdgeOfThreeTrianglesIsNeverActive`).

## References

- emeraude-base `docs/subsystems/source-tree/33-math-space3d-internal-edges.md` (the cone rule),
  `docs/subsystems/source-tree/20-math-space3d-triangle-mesh.md` (the flags, the neighbours).
- J. Rouwé, Jolt Physics, `ActiveEdges.h`, `MeshShape.h` (MIT).
