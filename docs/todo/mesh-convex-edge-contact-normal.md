---
id: mesh-convex-edge-contact-normal
title: A box pushed past a mesh's CONVEX edge still gets the normals of the facets beside it
status: open
priority: high
scope: Physics/NarrowPhase (generateMeshTriangle, judgeOnSurface), emeraude-base Contacts/InternalEdge
opened: 2026-10-28
tags: [physics, collision, defect]
---

# A box pushed past a mesh's CONVEX edge still gets the normals of the facets beside it

## Why

Found 2026-10-28 by a downstream demo (a car into an 8-sided lamp post, part of a static triangle mesh): every contact
of the car's chassis box with the post carried a FACET normal — (±0.92, 0, 0.38) or (±0.38, 0, 0.92) — while the car
moved along −Z and its front face met the post head-on. The solver pushes along those normals; the lateral parts
cancel when both sides are touched, a single oblique facet pushes the body sideways. (The impact EVENT was fixed
separately: it is measured along the pair's resultant impulse — `docs/subsystems/physics/02-physics-specific-rules.md`,
step 5.)

**Done, 2026-12-18** ([`../subsystems/physics/21-internal-edges.md`](../subsystems/physics/21-internal-edges.md)):
the internal-edge rule now judges the triangle's OWN point against the cone of the edge's two faces, on an active
edge. The two triangles that own the edge a box's face meets keep the box's normal — emeraude-base tests
`ABoxFaceOnAConvexRidgeKeepsItsNormal`, `ACapsuleLyingOnAConvexRidgeKeepsItsNormal`,
`ASphereOnAConvexRidgeKeepsItsNormal`, which fail on the code of before. For a sphere and a capsule the defect is
closed.

**What is left, for a box.** A facet of a post is a QUAD: two triangles joined by a flat diagonal. The triangle of
each facet that does NOT own the facing edge meets the box through that diagonal or through a vertex; the surface
carries no leaning normal there, so its manifold takes its facet's normal. Measured offline on emeraude-base's
generators with the testbed's post (8 sides, radius 0.25 m, turned 10°: the two facets beside the facing edge stand
12.5° and 32.5° off the box's course, the box moving along +X):

| The box's face, past the edge by | The 2 triangles that own the edge | The 12.5° facet's other triangle | The 32.5° facet's other triangle | The NEXT facet (57.5° off) |
|---|---|---|---|---|
| −1 cm (not touching yet) | (1, 0, 0) | — | — | — |
| 0 | (1, 0, 0) | (0.976, 0, 0.216), 3.8 mm deep | — | — |
| 1 cm | (1, 0, 0) | the same normal, 13.6 mm deep | (0.843, 0, −0.537), 8.3 mm deep | — |
| 3 cm | (1, 0, 0) | 33.1 mm deep | 25.1 mm deep | (0.537, 0, 0.843), 4.6 mm deep |

On the testbed's station (`collision-debug`, `BenchPostBox`: a 1 m box at 2.9 m/s) the speculative contacts stop the
box BEFORE it passes the edge: none of those manifolds pushes, and the station does not discriminate (it stops 1.4 mm
from where it did before the fix). A heavier or faster body — the car of the report — passes the edge within one step
and takes the oblique pushes.

Unreal Engine 5 / Unity: Chaos, PhysX and Jolt all process the triangle contacts of a (convex shape, mesh) pair
TOGETHER — pruned against the features of the face contacts, linked or merged when their normals are within 5°,
reduced to a few points (the names and the quotes: `../subsystems/physics/23-manifold-merge.md` § Against other
engines). Since 2026-12-19 the engine merges too (that file): the manifolds of one (body, surface) pair within 5° are
one manifold of 4 points. It does not settle this case: the facets beside the facing edge stand 12.5° and 32.5° off
it (45° between facets), so by the 5° rule each of their other triangles is its OWN group and still pushes along its
facet's normal (deduced from the rule, not measured on a post yet).
The PRUNING — a contact whose features a face contact already covers — is what Chaos (`FContactTriangleCollector`)
and Jolt's `InternalEdgeRemovingCollector` do and the engine does not: still BELOW both here.

## What remains

- [ ] The rule, an owner decision (unblocked on 2026-12-19: the contacts of a (body, surface) pair now reach the
  engine as ONE set, merged per direction — `../subsystems/physics/23-manifold-merge.md`,
  `Scene::appendSurfaceContacts()`): a group met through a vertex or a flat edge, whose points a group with a supported normal already covers, is
  dropped or folded into it instead of pushing along its facet's normal (Chaos's pruning by the features of the face
  contacts).
- [ ] A bench station that DISCRIMINATES: a body heavy or fast enough to pass the post's edge within one step, hit
  centred and off-centre; measure the lateral velocity and the yaw rate after the hit (expected: none when centred).
  The lamp post of the testbed's `city` demo is the real case. `BenchPostBox` still stops before the edge with the
  merge (largest tilt 0.17°, ends flat: run `docs/rundb/2026-12-19-rtx-3070-ti-manifold-merge.md`) — it does not
  discriminate.
- [ ] The impact event stays measured per pair, along the resultant impulse, whatever this item becomes.

## ⚠️ Traps

- "The edge is active" is true of the FACING edge only: the diagonal of each facet is a flat, inactive edge, and two
  of the four triangles that touch the box meet it there.
- Judging the manifold's point halfway between the two shapes, instead of the triangle's own point, flattens the true
  normal again (the defect of before: emeraude-base `docs/subsystems/source-tree/33-math-space3d-internal-edges.md`).
- Dropping every contact whose normal the surface does not carry is not the fix: a box resting on its edge along a
  grid line sank through the ground (run `docs/rundb/2026-12-18-rtx-3070-ti-internal-edges-bench-before-after.md`).

## References

- [`../subsystems/physics/21-internal-edges.md`](../subsystems/physics/21-internal-edges.md) (the rule, the measures,
  the comparison with other engines).
- J. Rouwé, Jolt Physics, `ActiveEdges.h` (MIT): `FixNormal()` keeps the given normal on an active edge. Bullet,
  `btInternalEdgeUtility.cpp` (zlib).
