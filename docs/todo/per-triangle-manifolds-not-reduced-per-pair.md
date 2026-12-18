---
id: per-triangle-manifolds-not-reduced-per-pair
title: A body on the ground or on a mesh gets one manifold per triangle — a box dropped flat tilts at the impact
status: open
priority: high
scope: Scenes/Scene.physics.cpp (ground and mesh manifolds), Physics/NarrowPhase, Physics/SoftStepSolver
opened: 2026-12-18
tags: [physics, collision, solver, defect]
---

# A body on the ground or on a mesh gets one manifold per triangle — a box dropped flat tilts at the impact

## Why

A box dropped FLAT on the flat ground does not bounce straight. Measured on the testbed's physics bench (`BenchBoxFlat`:
a 1 m, 10 kg box dropped flat from 5 m, its centre exactly over a grid vertex; 2026-12-18, Release, 60 Hz): it lands at
10 m/s, 8.9 cm inside the ground at the first contact, tilts by 1° during the impact (0.98°) and comes to rest 3.1 cm
aside. The tilt was there before the internal-edge rule (1.38°, 1.2 cm aside); the lateral drift moves with ANY change
of the contact set — 1.2 cm, 3.1 cm with the corrected normals, 7.9 cm when the contacts beside a face contact are
dropped — which is the mark of a solve that depends on redundant rows (run
`docs/rundb/2026-12-18-rtx-3070-ti-internal-edges-bench-before-after.md`, § The candidate rules).

Mechanism: each ground or mesh triangle the body overlaps gives its OWN manifold (up to 4 points), and they are all
solved one after the other. A 1 m box resting on a 1 m grid has 7 manifolds and 25 points for a contact that 4 points
describe; most points are duplicates on the shared edges and vertices. At a deep first contact it is worse: the
per-triangle separating-axis test answers a different axis on different triangles — a triangle that only clips the
box's corner answers a HORIZONTAL axis (2.8 cm out sideways is cheaper than 8.9 cm up).

Unreal Engine 5 / Unity / Jolt (their public sources and API references, read 2026-12-18; none was run on these
scenes):
- **Chaos** (UE5): `FContactTriangleCollector` "holds the contacts produced when colliding a convex shape against a
  non-convex triangular mesh, and provides methods to reduce the total set of contact points down to a minimum
  manifold" — `ProcessContacts()` ("reduces the set of contacts to a minimum"), `PhiTolerance` ("we remove contacts
  that are shallower by this much compared to the deepest contact"), the edge contacts pruned with the edges of the
  face contacts, the vertex contacts with the vertices of the face and edge contacts.
- **PhysX** (Unity's built-in 3D physics; `GuPersistentContactManifold.h`): the triangles' patches whose normals are
  within 5° are linked (`refineContactPatchConnective`), a patch's contacts are reduced for a box or a convex hull
  against a mesh (`reduceBatchContactsConvex`), and a pair keeps at most 6 manifolds of 6 points.
- **Jolt**: the manifolds of a body pair whose normals are within 5° are combined
  (`PhysicsSettings::mUseManifoldReduction`, on by default; `mContactNormalCosMaxDeltaRotation`), then pruned to 4
  points (`PruneContactPoints`: "no more than 4 are needed for a stable solution"); its
  `InternalEdgeRemovingCollector` drops a convex shape's ghost hits before that, on hits that carry the supporting
  FACES of both shapes.

The engine is BELOW the three today for a box and any future hull: more solver rows for a worse answer. Round bodies
are at their level since 2026-12-18 (`docs/subsystems/physics/21-internal-edges.md`).

What the internal-edge work measured about boxes (2026-12-18):
- The two-pass filter cannot be given to a box AS THE CONTACTS ARE TODAY: a box ↔ triangle manifold's points are the
  supports themselves, and a support only one triangle reports sits on an edge or a vertex a face contact covers.
  Dropped, the lateral excursion of a box sliding down a slope went from 6.6 cm to 25.1 cm, that of the flat drop
  from 1.0 cm to 6.4 cm (emeraude-base `docs/subsystems/source-tree/33-math-space3d-internal-edges.md`: on one
  resting pose, two supports 4.2 cm and 2.7 cm deep were dropped).
- A box pushed past a CONVEX mesh edge takes a facet normal beside the one it faces (what is left of item
  `mesh-convex-edge-contact-normal`, which waits for this one): each triangle is judged alone, and nothing says
  that two of them describe the same face of the box.

## What remains

- [ ] Owner decision — the merge rule: which manifolds of a (body, surface) pair are merged (same normal within a
  tolerance), how the points are reduced to 4 (deepest point, then the largest area — as `BoxBox` does), and which
  feature ids the merged points carry (the warm start matches points by feature id from one step to the next: an id
  that changes every step loses the accumulated impulse and makes resting contacts jitter).
- [ ] The deep first contact: decide whether a triangle whose answer is not its face normal may contribute to a merged
  manifold at all.
- [ ] Once a pair's contacts are ONE reduced set, decide whether a box goes through the two-pass filter as round
  bodies do (`NarrowPhase::judgeOnSurface()` sends a box to the cone rule alone today) — Chaos' collector and
  Jolt's prune first, then reduce.
- [ ] Proof: `BenchBoxFlat` (tilt, lateral drift: 0.98° and 3.1 cm today), `BenchSlopeBox`, `BenchBoxEdge`,
  `BenchGroundSlide` (must stay 23.06 m, straight), the stacks (`BenchStackA` – `E`), a box resting on a mesh,
  `BenchPostBox` pushed PAST the post's edge (today's station does not discriminate), the solver's row count per step
  on a ground scene, and the `city` replay digests re-recorded on the three OS.

## ⚠️ Traps

- It changes EVERY contact of a box or a hull with the ground and with a mesh: every bench station moves. Compare the
  physics (rest height, drift, pause cycle), not the bits.
- A sphere has one point per triangle and its neighbours' contacts are edge contacts: the reduction must come AFTER
  the internal-edge rule, on what that rule kept.

## References

- `Scenes/Scene.physics.cpp`: `GroundContactCollector`, the body-against-mesh visit, `appendManifold()`.
- D. Gregorius, "Robust Contact Creation for Physics Simulations", GDC 2015 (manifold reduction).
- Found while proving the internal-edge work (`docs/subsystems/physics/21-internal-edges.md`; item
  `mesh-convex-edge-contact-normal`, blocked by this one).
- Epic Games, Chaos `FContactTriangleCollector` (public API reference); NVIDIA PhysX,
  `GuPersistentContactManifold.h` (public source); J. Rouwé, Jolt Physics (MIT):
  `PhysicsSettings::mUseManifoldReduction`, `PruneContactPoints`, `InternalEdgeRemovingCollector.h`. Ideas only, no
  code taken.
