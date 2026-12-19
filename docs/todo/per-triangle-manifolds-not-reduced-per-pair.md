---
id: per-triangle-manifolds-not-reduced-per-pair
title: A body on the ground or on a mesh gets one manifold per triangle — a box dropped flat tilts at the impact
status: in-progress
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

## Owner decisions (2026-12-18)

- **The merge rule** ("Normale à 5°"): the manifolds of one (body, surface) pair whose normals are within 5° (Jolt's
  and PhysX's value) are ONE manifold, with the normal of the deepest of them; a body across a real ridge keeps one
  manifold per side.
- **The reduction** ("Gregorius de la base"): the one `BoxBox` and `BoxTriangle` use (the deepest point, the farthest
  from it, the two largest triangle areas on either side; ties on the feature id), taken out of their detail and made
  public beside `ContactManifold` in emeraude-base.
- **The warm start** ("Groupe + traits boîte"): a merged manifold finds the previous step's manifold of the same pair
  whose normal is within 5° (the best aligned); a point that names a feature of the BODY alone (a box's corner, a
  sphere's one point) keeps an id without its triangle — a corner keeps its id whatever triangle reports it, and two
  points with the same id are one point (the deeper kept).
- **The deep first contact** ("Corriger puis fusionner"): the cone rule corrects a box's contact as today, then it
  joins the group of its normal; a box does NOT go through the two-pass filter (it dropped real supports, lot 2: a
  slide's drift 6.6 → 25 cm). To discuss again after the measurement.
- **Every shape** ("Toutes formes", Jolt's and Chaos' scope): a ball's points in one group become one point with a
  stable id — its warm start survives the change of triangle, its rolling resistance counts once instead of once per
  triangle. Every ball station moves.
- **The algorithm lives in emeraude-base** ("Base + tests"): a generic merge, proven by its unit tests; each
  generator says which of its ids name a feature of its shape alone; the engine only wires it to the ground and to
  the meshes.
- **The minor defaults** (accepted as proposed): a point that does not name a feature of the shape alone keeps an id
  with its triangle, so a solver point's id is 64 bits; the solver's cache is ordered by pair, to find the previous
  group within 5°; at most 8 groups per pair, a ninth normal passes unmerged as today; the reduction is incremental
  (4 kept + 4 new → 4: bounded, deterministic; Jolt prunes beyond 32 points); a point's depth is not projected on
  the group's normal (at most 0.4 % at 5°).

## Owner decisions (2026-12-19)

- **A box meets the face across an internal edge** ("Recalculer le long de la face"): when the cone rule turns a box's
  contact to the face normal, the contact is generated again along that face (base
  `computeContactManifoldAlongFace()`), not projected — the projected side contacts took a corner's place in the
  merge (`BenchBoxEdge` rested tilted by 0.25°).
- **`BenchBoxEdge` is rolled 40°** ("Station à 40°"): at 45° exact contacts keep the box balanced on its edge.

## What remains

- Done on Linux (2026-12-19), uncommitted: the base (the public reduction, the classifiers, the merge, the face
  regenerated, 17 tests), the engine (64-bit ids, the cache by pair and its lookup by normal, the ground's and the
  meshes' merge, the face met before the one-sided rule), the proof (`docs/subsystems/physics/23-manifold-merge.md`,
  run `docs/rundb/2026-12-19-rtx-3070-ti-manifold-merge.md`).
- [ ] The peers, after the owner's push: Windows and macOS build it, run the base suite, record the bench identical to
  Linux by cycle, and replay the new `city` reference to the same digests.
- [ ] Not done, the owner to decide: `BenchPostBox` pushed PAST the post's edge (today's station does not
  discriminate; it is item `mesh-convex-edge-contact-normal`'s); the residual 0.15° tilt of `BenchBoxFlat` at the
  impact, which arises in the solve (doc 23 § Traps).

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
