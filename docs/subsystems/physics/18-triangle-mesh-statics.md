## Static triangle meshes (physics overhaul P5, 2026-10-02)

A building, a staircase or a ramp collides as ITS TRIANGLES instead of a box (owner decisions 13, `docs/physics-overhaul.md`).

### Use
- Explicit, per entity: `Physics::TriangleMeshCollisionModel` (`src/Physics/TriangleMeshCollisionModel.hpp`) on an
  entity (`setCollisionModel()`). `TriangleMeshCollisionModel::fromShape(shape, twoSided, activeEdgeCosine)` builds it
  from a `VertexFactory::Shape` (nullptr when no triangle is valid). Existing scenes do not change: nothing converts a
  visual to it; a glTF / USD loader option comes later.
- `Toolkit::generateTriangleMeshInstance< StaticEntity >(name, shape, material, properties, twoSided)`: the instance of
  `generateRenderableInstance(shape)`, then the mesh model from the same shape, and `setCollidable(true)`.
- ONE-SIDED by default: only the front face collides (the winding normal); `fromShape()` reverses a triangle whose
  winding opposes its vertices' normals, so the front face is the one the author's normals point out of. Two-sided on
  request (a thin panel, an open surface).
- The triangles live in the entity's local space; its frame's scaling applies (a mirroring frame keeps the front face
  pointing out). The mesh is an emeraude-base `Space3D::TriangleMesh` (SAH hierarchy, active edges — base
  `docs/subsystems/source-tree/20-math-space3d-triangle-mesh.md`), shared between entities through a `shared_ptr`.
- Never solved as a body (no mass, no inertia): a MOVABLE entity carrying it is kinematic (`isSolvedBody()`).

### Where the step meets it (`Scenes/Scene.physics.cpp`)
- Pairs (step 2): a body ↔ mesh pair gives ONE MANIFOLD PER TRIANGLE met in the body's box (+ the speculative margin),
  each from `NarrowPhase::generateMeshTriangle()` — the base body ↔ triangle contacts, dropped when they push a body
  out of a one-sided triangle's back, then judged on the surface (the internal edges, below) — with the triangle
  index + 1 as the sub key (warm starting). A ROUND body's manifolds on one mesh are judged TOGETHER (one
  `Physics::SurfaceContactFilter` per pair, flushed after the last triangle): fewer manifolds than triangles may
  come out. Two meshes never meet.
- The kinematic character: its sweep keeps the earliest front-face hit (`NarrowPhase::acceptMeshHit()`), its
  depenetration uses `capsuleMeshTriangleContacts()`, one filter per mesh.
- The continuous pass (step 4b): a mesh obstacle is swept triangle by triangle, front-face hits only
  (`acceptMeshHit()`). A wheel's cast: the same, then the slope limit on the normal it kept.
- **Internal edges** (2026-12-18, [`21-internal-edges.md`](21-internal-edges.md)): each of those sites gets the
  triangle's surroundings from `TriangleMeshCollisionModel::forEachWorldTriangle()` (`WorldSurroundings`: the base
  mesh's flags and neighbours, in world space). A contact normal the surface does not carry at that point — the near
  edge of the triangle AHEAD, on a flat run of triangles — becomes the face normal, and a round body's contact there
  is dropped when the body rests on the face beside; a REAL convex edge (an active one) keeps a normal inside the
  cone of its two faces. Until that date the correction judged the point halfway between the two shapes and
  flattened the normal of a real convex edge too (a ball reaching a ridge was kicked just before it: `BenchRidgeBall`;
  the base tests `ASphereOnAConvexRidgeKeepsItsNormal` and its siblings fail on that code).
- Its world box is thickened by 1 mm on each side (`BoundsPadding`): a flat mesh's box would be refused by
  `AACuboid::isValid()` (zero thickness).

### Measured (`collision-debug` ROW 7, z +26 to +38; Linux, 3 launches bit-identical, the 32 older stations unchanged)

| Station | Setup | Result |
|---|---|---|
| `BenchMeshSlider` / `BenchBoxSlider` | a 1 m box at 4 m/s across a floor of 288 coplanar triangles / across a box solid | the same stop (x −19.925 / −19.926); on the mesh y exactly 1.0 all along and ω ≤ 0.0017 rad/s, on the box y range 0.18 mm and ω ≤ 0.0026: the shared edges are not felt |
| `BenchWalkMeshRamp` | a walker at 1 m/s up a 30° mesh ramp | the trajectory of `BenchWalkRamp` on its box ramp (max y 3.097, the same x at every cycle, 20 m apart) |
| `BenchWalkMeshStairs` | a walker up six 0.25 m steps that are ONE mesh | climbs to 1.51 m |
| `BenchMeshBall` | a ball dropped from 5 m on a mesh slab | rests on its top (y 1.0) |
| `BenchMeshUpBall` | thrown up at 8 m/s under a ONE-sided panel facing up (y 3) | goes through it (apex 4.246, theory 4.26), lands on it (y 3.5) |
| `BenchMeshUpBallTwo` | the same under a TWO-sided panel | bounces off the underside (apex 2.499 = 3 − r), lands on the ground |
| `BenchMeshBullet` | a ball at 80 m/s (1.33 m per step) against a vertical two-sided mesh panel with no thickness | stopped at x 74.495 (the panel at 75 minus the radius), bounced |

### Traps
- Rolling back on the ground afterwards, `BenchMeshBullet` was kicked upward on the FLAT ground (not the mesh) until
  2026-12-18: the ground had no internal-edge rule. Fixed ([`21-internal-edges.md`](21-internal-edges.md), § Measured).
- A BOX on a mesh still gets one manifold per triangle, none merged or reduced (item
  `per-triangle-manifolds-not-reduced-per-pair`): past a convex edge it can take the normal of a facet beside the
  one it faces (what is left of item `mesh-convex-edge-contact-normal`).
- A mesh's border is an ACTIVE edge: a mesh laid flush on the ground, or two meshes meant to continue each other,
  meet a body with a real edge. A ridge built from two shapes must share its vertices to the bit (the mesh joins its
  triangles by position).
- A station's lane must be its own: a walker going on past its ramp climbed the stairs placed on the same line.
- A new `CollisionModelType` must reach EVERY `switch ( model->modelType() )`: the Linux GCC build passed with
  `clipInsideBoundaries()` (removed since) and `accumulateBoundaryCorrection()` missing `TriangleMesh`, macOS clang refused them
  (`-Werror,-Wswitch`, engine `8a890f9f`; the mesh is clamped by its world box there, as a box). Run the clang
  syntax pre-check on the touched TUs before pushing.
