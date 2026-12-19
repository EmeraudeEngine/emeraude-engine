## The contacts of a body with a surface merged per direction (2026-12-19)

> Item `per-triangle-manifolds-not-reduced-per-pair` (high), closed on 2026-12-19 once proven on the three OS (run
> `2026-12-19-multi-manifold-merge-three-os`); its owner decisions are kept below (§ The owner's decisions, as
> given). The algorithm is emeraude-base's
> (`Contacts/ManifoldMerge.hpp`, base doc `34-math-space3d-manifold-merge.md`); this file says how the engine wires
> it, what it changed in the physics, and what the proof measured. Run:
> [`../../rundb/2026-12-19-rtx-3070-ti-manifold-merge.md`](../../rundb/2026-12-19-rtx-3070-ti-manifold-merge.md).

### The defect

The ground and a triangle mesh are met triangle by triangle, and each triangle a body overlapped gave the solver its
OWN manifold: a 1 m box resting on a 1 m grid carried 7 manifolds and 25 points for a contact its 4 corners describe,
most of them duplicates on the shared edges and corners. The solve depended on those redundant rows: a box dropped
FLAT from 5 m tilted by 0.98° at the impact and rested 3.1 cm aside, and its lateral drift moved with any change of
the contact set (1.2, 3.1, 7.9 cm). Jolt, PhysX and Chaos merge such contacts; the engine was below the three
(`21-internal-edges.md` § Against other engines, as it stood on 2026-12-18).

### The contract (owner decisions, 2026-12-18 and 2026-12-19)

1. **Per (body, surface), per direction**: the manifolds of ONE body with ONE surface (the ground, or one mesh entity)
   whose normals are within 5° (`SoftStepSolver::GroupNormalCosine`, cos 5° — Jolt's and PhysX's value) are ONE
   manifold, with the normal and the name (sub key) of the deepest of them, reduced to 4 points. A body across a real
   ridge keeps one manifold per side. Every shape: a ball's points in one group are one point.
2. **The points a body owns keep their id**: a box's corner reported by two triangles is one point (the deeper),
   whatever triangle reports it; any other point carries its triangle in the high word of a 64-bit id
   (`SoftStepSolver::Point::featureId`). The classifier per model type: `NarrowPhase::surfaceShapeFeature()` (point and
   sphere → the sphere's, box → the box's, capsule → never; a mesh body never meets a surface).
3. **The warm start follows the group**: a merged manifold (`Manifold::warmStartByNormal`) starts from the previous
   step's merged manifold of the same pair whose normal is within 5°, the best aligned, whatever triangle names it
   (`SoftStepSolver::findCached()`); the cache is a `std::map` ordered by pair, so one pair's entries are neighbours.
   Every other manifold finds its own key, as before.
4. **A BOX meets the FACE across an internal edge** ("Recalculer le long de la face", 2026-12-19):
   `NarrowPhase::meetFaceAcrossInternalEdge()` — when the cone rule turns a box's contact to the face normal, the
   contact is generated AGAIN along that face (base `computeContactManifoldAlongFace()`: the box's incident face
   clipped by the triangle, true depths, the box's corner ids), on the side of the box's CENTRE — and this happens
   BEFORE the one-sided rule, which then judges the face contact (§ Traps).
5. **A round body still goes through the two-pass filter first** (`21-internal-edges.md`), then the merge; a box does
   not go through the filter (it dropped real supports).

Where: `Scene.physics.cpp` — `GroundContactCollector` (the ground, flushed in `finish()`) and the body-against-mesh
visit collect `Space3D::SurfaceContact{manifold, triangle}` into one scratch vector reused across bodies and steps
(`Scene::m_physicsSurfaceContacts`), then `appendSurfaceContacts()` calls the base merge and
`appendMergedManifold()` makes the solver manifolds (sub key = the deepest member's triangle + 1). At most 8 groups
per (body, surface): a ninth direction passes unmerged, as before.

### Measured (collision-debug bench, Release, Linux, against the round-core tree of 2026-12-18)

The 58 stations over 5400 cycles (`physics-bench.py`); before = the tree of run
`2026-12-18-multi-round-core-three-os.md` (bit-identical on the three OS), after = this code.

| Station | Before | After |
|---|---|---|
| `BenchBoxFlat` (1 m box dropped flat from 5 m over a grid vertex) | tilts 0.980°, rests 3.07 cm aside, asleep at 108 | tilts 0.151°, rests 1.37 cm aside, asleep at 105 |
| `BenchPushedBox` (pushed by a walker) | tilts up to 2.87° | 1.49° |
| `BenchSlopeBox` | 4.03 m, asleep at 203 | 3.94 m, asleep at 186 |
| `BenchTipCube` / `DynTopCube` | overshoot to 95.7° / 95.9°, asleep at 293 / 298 | 91.6° / 91.5°, asleep at 266 / 266 |
| `BenchBoxEdge` (a box dropped on an edge, now rolled 40°: § Traps) | (45°) falls on a face, asleep at 169 | (40°) falls onto the face on its centre's side, flat, asleep at 137 |
| `BenchGroundSlide` (theory 23.07 m, straight) | 15.6426 m within the recorded window | 15.6431 m, straight |
| `BenchMeshBall` / `BenchMeshUpBallTwo` (balls on a mesh floor, pushed by a walker at cycle 2414, the first hitting the second at 3377) | leave their lane (2.8 m and 3.9 m aside), asleep at 4511 / 4702 | keep their lane to the bit (ONE value of z over the 5400 cycles), roll on to x 87 / 88 (§ What moved) |
| The stacks (`BenchStackA` – `E`) | the bottom box at 0.49990 | 1.3 mm lower (§ What moved) |
| `BenchFastBox`, `BenchPostBox`, `BenchHitBox`, `BenchMeshSlider` | largest tilt 0.06°, 0.04°, 0.006°, 0.002° | 0.18°, 0.17°, 0.03°, 0.01° — every one ends flat (≤ 0.007°) |

- Unchanged to the bit: 20 stations — the cars (`BenchCarIdle`, `…Straight`, `…Turn`, `…LowGrip`), the walkers but
  the pusher and the mesh ramp, the platforms, the spinner, the bullets against a wall, `BenchBoxSlider` (a box on a
  box), `BenchGrooveBallB`.
- **The solver's rows** (a temporary probe, collision-debug, every 30th step of the first 690): the contacts the merge
  received — what the solver received before, one manifold per triangle — against what it gave. Busiest step (90):
  166 manifolds / 525 points → 21 / 54; at rest (step 600): 14 / 32 → 6 / 9. The whole step at 90: 28 manifolds, 69
  points (bodies against bodies included).
- The `city` replay (a 16 s drive over the relief): a file recorded on this code replays to the same digests on its
  1162 cycles. A file recorded before diverges (expected: the contacts changed).
- 0 `VUID-` with the validation layer loaded (collision-debug).

### What moved, and why

- **The rest depth is now ONE value**: every box and ball resting on the ground stands 0.28 mm in (y 0.49972 for a
  0.5 m half height) — the single-row soft-contact rest depth, the same as a box on a box. The 0.02 – 0.05 mm of
  before came from several parallel rows sharing the weight.
- **A stack sinks 1.3 mm more**: its bottom box carries the weight of five on one set of 4 rows.
- **Rolling resistance is counted once per contact, not once per triangle**: a ball on a mesh rolls farther than
  before (`BenchMeshBall`, `BenchMeshUpBallTwo` do not sleep within the 90 s) — and keeps its lane, where the
  per-triangle rows pushed it 2 m aside. Expected by the owner's decision ("Toutes formes").
- The largest tilt of a few boxes grew by hundredths of a degree (`BenchFastBox` 0.06 → 0.18°): one row set instead of
  several averaged ones; each ends flat.

### ⚠️ Traps (each met during the proof)

- **A corrected contact is not a contact along the new normal.** The cone rule keeps the positions and projects the
  depths: a box's SIDE face that met a triangle beside, turned upward, kept about none of its depth at a place off
  the box's bottom, and once merged the reduction's area rule chose it over a real corner (`BenchBoxEdge` rested
  tilted by 0.25°). Hence rule 4: the contact is generated again along the face.
- **The face must be met BEFORE the one-sided rule.** Across an internal edge (a cell diagonal), the separating axis
  of a box tilted by a hair can lie along the surface and lean upward: the one-sided rule dropped that triangle's
  contact and one corner with it (`BenchBoxFlat`: 3 corners and a crossing from the second step on). Met first, on the
  side of the box's centre — never the sign of that hair — the corner is back (8 members, 4 corners).
- **Exact contacts keep an exact equilibrium**: a box rolled EXACTLY 45° and dropped with its edge on a grid line has
  its centre over the edge; every point lies on that line, no torque tips it, and it sleeps balanced on its edge
  (y 0.71517). Before, wrong asymmetric contacts tipped it. The station is rolled 40° (owner, 2026-12-19: its centre
  6.2 cm aside, a determined answer).
- **The merged manifold of an impact can be symmetric while the box still tilts**: at `BenchBoxFlat`'s impact step the
  merged manifold holds the 4 corners at the same 10.9 cm (probe), yet the box leaves it tilted by 0.145°. The
  asymmetry arises in the solve (likely the sequential order of the points at a deep impact; not investigated).

### Against other engines (public sources and API references, read 2026-12-18; none run on these scenes)

| Engine | What it does | Where this engine stands |
|---|---|---|
| Jolt Physics (MIT) | The manifolds of a body PAIR within 5° combined (`PhysicsSettings::mUseManifoldReduction`), pruned to 4 points (`PruneContactPoints`); hits are never altered, the internal-edge collector drops or passes them. | Equal in structure (5°, 4 points), per (body, surface). The box's face contact is generated along the face instead of a voided hit dropped. |
| NVIDIA PhysX — Unity's built-in 3D physics | Patches of a mesh's triangles within 5° linked, each reduced; up to 6 manifolds of 6 points per pair. | Equal: 8 groups of 4 points per (body, surface). |
| Unreal Engine 5, Chaos | `FContactTriangleCollector`: the contacts pruned by the features of the face contacts, then reduced to a minimum manifold. | Equal: duplicates are one point by their id, then the reduction. |

The sources behind the table, as read on 2026-12-18 (moved from the closed item):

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

### Not proven

- Not run on AMD hardware. (Windows and macOS: built without a warning, the base suite passed, the bench and the
  `city` replay identical to Linux to the bit — run `2026-12-19-multi-manifold-merge-three-os`, 2026-12-19.)
- No relief-ground station compares before and after (the bench's ground is flat); a car's drive on the relief is
  proven identical on the three OS, not compared with the code before.
- The cost of the merge per step was not measured (the solver works on about 8 to 10 times fewer surface rows).
- The residual 0.15° tilt of `BenchBoxFlat` (above): item `symmetric-impact-tilts-a-box-in-the-solve` (high,
  2026-12-19).

### The owner's decisions, as given (moved from the closed item)

#### 2026-12-18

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

#### 2026-12-19

- **A box meets the face across an internal edge** ("Recalculer le long de la face"): when the cone rule turns a box's
  contact to the face normal, the contact is generated again along that face (base
  `computeContactManifoldAlongFace()`), not projected — the projected side contacts took a corner's place in the
  merge (`BenchBoxEdge` rested tilted by 0.25°).
- **`BenchBoxEdge` is rolled 40°** ("Station à 40°"): at 45° exact contacts keep the box balanced on its edge.

