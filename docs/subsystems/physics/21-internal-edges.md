## Internal edges: a body on the ground or on a mesh is met triangle by triangle (2026-12-18)

A dynamic body, a character's capsule, a swept shape and a wheel all meet the ground and a static mesh ONE TRIANGLE
AT A TIME, and a triangle answers as if it stood alone: the closest feature of the triangle AHEAD of a rolling or
sliding body is its near edge, with a normal that leans back against the motion. On a flat surface that contact is a
GHOST — it kicks, brakes and deflects a body where nothing stands; on a real convex edge the same kind of normal is
the true one. Until 2026-12-18 the ground did nothing about it (a ball kicked upward on the flat ground was first
seen on 2026-10-02 — item `ground-kicks-fast-rolling-ball`, closed once the fix was validated on the three OS), and
the mesh's correction also flattened the normal of a real convex edge. The ground's defect is fixed; the mesh's is reduced to what a BOX still gets (item
`mesh-convex-edge-contact-normal`).

The two mechanisms are emeraude-base's: `Contacts/InternalEdge.hpp` (the cone rule) and
`Contacts/InternalEdgeFilter.hpp` (the two-pass filter) — base
`docs/subsystems/source-tree/33-math-space3d-internal-edges.md` holds the rule, the filter, their tests, their
mutation proof and the references read. This file says how the engine applies them, what was measured, and where it
stands against other engines.

### The rule (owner decisions, 2026-12-18)

1. **The cone of the neighbours**: a contact normal that is not its triangle's face normal is kept only when the
   surface carries it at that point — on an ACTIVE edge, inside the cone of the two faces; on a corner, along no edge
   that leaves it; never on the face. Otherwise it becomes the face normal and the depth is projected on it.
2. **Everywhere a triangle is met**: the five sites of the ground and their mesh twins (table below).
3. **The active-edge flags stay**, as the fast path: an inactive edge answers without reading the triangle across.
   ONE threshold for every surface, `Physics::ActiveEdgeCosine` (cos 5°). Removing the flags is item
   `remove-active-edge-flags-from-triangle-mesh` (unranked).
4. **The contacts of a ROUND body with one surface are judged TOGETHER** (the two-pass filter): a contact on an edge
   or a corner is dropped when the body already rests on the face beside. A BOX keeps rule 1 alone, triangle by
   triangle; since 2026-12-19 a box contact that rule 1 turns to the face normal is generated again along the face,
   and every body's contacts with one surface are merged per direction (`23-manifold-merge.md`).

### What a triangle answers about its surroundings

`Physics::TriangleSurroundingsInterface` (`src/Physics/TriangleSurroundingsInterface.hpp`): `isEdgeActive(edge)`,
`apexAcross(edge, apex)`, `fanAround(corner, fan)`, in world space, valid during ONE callback only. Beside it:
`Physics::ActiveEdgeCosine`, `Physics::EdgeContactTolerances` (a point within 1 mm of an edge or a corner lies on it; a
normal may lean by sin 1°) and `Physics::SurfaceContactFilter` (the base filter, a `uint64_t` key kept with each
manifold).

| Surface | Implementation | Where the answers come from |
|---|---|---|
| A ground (a grid: flat or a terrain) | `Scenes::GridTriangleSurroundings` (`src/Scenes/GroundTriangles.hpp`), built by `visitGridTriangles()` for `GroundTriangleVisitor::onTriangle(triangle, featureId, surroundings)` | The grid itself (base `Grid::triangleApexAcross()`, `triangleFanAround()`). No flag is stored: an edge's activity is COMPUTED when asked (`InternalEdge::isSharedEdgeActive()`), which only a contact on an edge or a corner with a normal that is not the face's does. A border of the ground is active. |
| A static triangle mesh | `TriangleMeshCollisionModel::WorldSurroundings`, built by `forEachWorldTriangle(frame, region, function)` | The base mesh's flags and neighbours (computed once, when the mesh is built), its points taken through the entity's frame. ⚠️ The flags are those of the mesh's OWN space: a non-uniform scaling changes the angle between two faces, not their flag. |

### Where it is applied (`Scenes/Scene.physics.cpp`, `Physics/NarrowPhase`)

| Site | On the ground | On a mesh | Form |
|---|---|---|---|
| A body's contacts (steps 3 and 2 of the physics step) | `GroundContactCollector` → `NarrowPhase::generateGround()`; one filter per body, `finish()` after the visit | the body ↔ mesh visit → `generateMeshTriangle()`; one filter per (body, mesh) pair | manifold |
| The continuous pass (step 4b) | `ContinuousGroundSweep` → `acceptGroundHit()` | → `acceptMeshHit()` | hit |
| A character's sweep | `SceneCharacterWorld::sweep()` → `acceptGroundHit()` | → `acceptMeshHit()` | hit |
| A character's depenetration | `penetrationCorrection()` → `capsuleGroundContacts()`; one filter per call | → `capsuleMeshTriangleContacts()`; one filter per mesh | manifold |
| A wheel's cast | `WheelGroundCast` → `acceptGroundHit()`, THEN the slope limit | → `acceptMeshHit()`, then the slope limit | hit |

- **The manifold form** goes through `judgeOnSurface()` (`NarrowPhase.cpp`): a sphere, a point and a capsule go to the
  filter (`SurfaceContactFilter::add()`: a contact by a triangle's FACE is final at once, any other waits for
  `flush()`); a box gets `correctInternalEdgeNormal()` and is final at once. A caller hands the filter whatever the
  shape and ALWAYS flushes after the last triangle — a contact kept aside exists nowhere else. The solver sorts the
  manifolds by key, so the order they come out in changes nothing.
- **The hit form** (`acceptGroundHit()`, `acceptMeshHit()`) replaces the NORMAL only — the point and the fraction are
  the cast's — after the one-sided test.
- A wheel's slope limit (`VehicleSettings::maxSlopeAngle`) and a character's walkable test read the FINAL normal: the
  one the surface carries, not the cast's.
- The sub key of a manifold is unchanged (ground: the triangle's feature id + 1; mesh: the triangle index + 1): the
  warm start still matches a contact from one step to the next.
- Not concerned — they receive the surroundings and ignore them on purpose: a RAY (`Scene::castRay()`'s
  `RayGroundVisitor`: a ray has no size, it meets a face and takes the face normal), the ground recovery's height
  probe (`GroundHeightProbe`, step 1b: the triangle vertically under the centre) and the console's surface probe.

### Why the cone rule alone is not enough for a ball (measured)

A replaced contact keeps its POINT. The triangle ahead of a ball answers at its near edge, up to √(2 r m + m²) ahead
of the ball's centre (14 cm for a 0.5 m ball and the 2 cm speculative margin). With the face normal that contact no
longer points at the ball's centre: the solver reads the ball's SPIN at that point (ω × lever, 10 rad/s × 0.14 m) as
an approach speed and pushes. Measured with the cone rule alone (`BenchGroundRoll`, below): the ball is still kicked
by up to 0.61 m/s in one cycle, drifts 9.0 m off its lane and stops after 95 m. The contact has to go, not only its
normal — hence rule 4.

Three other candidates were measured before the two-pass filter was chosen: dropping EVERY unsupported contact (a box
resting on one of its edges, exactly along a grid line, SANK through the ground — its centre down to 14 cm under the
surface, never asleep: both triangles answer the box's 45° face axis); dropping a contact when the triangle beside
carries the body by its face, with no state (as good on the balls, but no engine below does it, and a box lost the
same supports as with the next one); the two-pass filter for EVERY shape (a box lost supports only one triangle
reports: the lateral excursion of `BenchSlopeBox` went from 6.6 cm to 25.1 cm, that of `BenchBoxFlat` from 1.0 cm to
6.4 cm — base doc 33, § The two-pass filter). The four candidates side by side: the run file, § The candidate rules.

### Measured (`collision-debug`, Release, Linux, 60 Hz; run `2026-12-18-rtx-3070-ti-internal-edges-bench-before-after`)

58 stations recorded on 5400 consecutive cycles (scene cycles 60 to 5459), before (the engine of the day before,
with the new stations) and after. 22 stations are identical to the bit; 36 differ, each one reviewed: ONE got worse,
`BenchBoxFlat` (last row).

| Station | What it is | Before | After |
|---|---|---|---|
| `BenchGroundRoll` | a 0.5 m ball rolling at 5 m/s on the FLAT ground between two grid lines, no angular drag; a wall 190 m away | 50 upward kicks of more than 0.2 m/s in one cycle (up to 0.69), braked to 4.62 m/s after one second and 1.53 m/s after 38 s, 8.9 m off its lane when it should reach the wall, 16.3 m in the end — it never reaches it | 5.022 m/s all the way (5.0224 to 5.0227), its height constant within 0.03 mm (0.4961 m: 3.6 mm under its height at rest — § Traps, the rolling ball), no kick, 6.4 mm off its lane over the 184 m recorded; meets the wall at cycle 2264 (where its spin lifts it 10 cm against the wall, as friction must), asleep at 2311 (since the round core of 2026-12-18: 0.4997 m, on its lane to the bit, rolling back from the wall — `22-round-core-separation.md`) |
| `BenchGroundSlide` | a 1 m box sliding flat from 8 m/s, combined friction 0.14 (theory: 23.07 m in 5.77 s) | stopped after 5.6 m (cycle 157), pushed 4.6 m aside, lifted 3.6 cm, tilted up to 3.7° | 23.06 m in a straight line (0.9 mm aside), 1.387 m/s² = μ g, never lifted (0.03 mm) nor tilted, stopped at cycle 346, asleep at 372 |
| `BenchRidgeBall` | a ball rolling at 9 m/s up a 5° slope of ONE mesh, over its ridge (a 10° break: an active edge), between two rows of cells | kicked on the way up (+1.1 m/s in one cycle, twice, before the ridge), 6.6 m/s at the ridge, drifting sideways at 0.48 m/s: 42 m of drift in the end | loses 0.0102 m/s per cycle (5/7 g sin 5° = 0.61 m/s²), 7.94 m/s at the ridge (cycle 106), leaves on its tangent, 16 cycles of free flight, lands 2.24 m further; its lane kept to the bit over the roof and down to the wall |
| `BenchRidgeSlowBall` | the same at 2.5 m/s, along a row of vertices | 10.4 m of lateral drift | passes the ridge VERTEX at 1.19 m/s (theory 1.20) without leaving the surface — its vertical velocity turns by at most 0.049 m/s per cycle; lane kept to the bit; asleep at cycle 659 |
| `BenchMeshBullet` | after its bounce off a mesh wall, a ball coming back along the flat ground at 30 to 33 m/s when the recording starts (sliding: its angular drag holds its spin under 12 rad/s) | kicked upward where nothing stands (+4.69 m/s at cycle 102, its centre up to 2.39 m), 3.83 m off its lane | no kick (its centre never above 0.4999 m), its lane kept to the bit, asleep at cycle 713 |
| `BenchBulletTurnedBox` | a 0.2 m box that ends up landing on the ground at 1.8 m/s (cycle 2970) | stopped dead and thrown up at the landing (1.77 → 0.16 m/s forward, −0.10 → +0.75 m/s up in two cycles), tumbling | goes on along the ground, flat, at 1.71 m/s to the wall 62 m further |
| `BenchHitBox` | a 1 m box on the ground, hit by a ball at 80 m/s | hops (+0.46 m/s, 5.4 cm) | slides (its height within 0.01 mm), 0.31 m further |
| `BenchGrooveBallC` | a ball without spin dropped from 8 m on the flat ground, exactly over a grid line | bounces straight once, then is thrown sideways at its second bounce (+0.96 m/s on X and on Z, cycle 201) and ends 7.5 m away | bounces on the spot: ONE value of x and of z over the 5400 cycles |
| `BenchSlopeBall`, `BenchBulletPairA` / `B` | balls ending their run on the flat ground | 2.6 to 4.2 cm off their lane | on their lane to the bit (ONE value of z over the 5400 cycles) |
| `BenchPostBox` | the flat face of a box at 2.9 m/s onto the facing EDGE of an 8-sided mesh post (facets 12.5° and 32.5° off its course) | stops against it, yaw rate up to 0.058 rad/s | the same stop (1.4 mm apart), yaw rate up to 0.009 rad/s. ⚠️ This station does not discriminate: the two facet contacts pinned the box as the true normal does. The proof is the base test `ABoxFaceOnAConvexRidgeKeepsItsNormal`, which fails on the code of before. |
| `BenchBoxFlat` | a 1 m box dropped flat from 5 m over a grid vertex | tilts 1.38° at the impact, rests 1.2 cm aside | tilts 0.98°, rests 3.1 cm aside — BELOW the reference then; 0.15° and 1.4 cm since the merge of 2026-12-19 (`23-manifold-merge.md`) |

- Identical to the bit: the drops and the bounces (`BenchBallHalf`, `BenchBallFull`, `BenchFastBall`, `BenchFastBox`,
  `BenchBuriedBall`, `BenchBuriedBox`), the bullets against the wall, the box sliding on a floor of coplanar mesh
  triangles and its twin on a box solid (`BenchMeshSlider`, `BenchBoxSlider`: the mesh's flat edges were already
  handled), the platforms, the spinner, `BenchCarIdle`, `BenchCarLowGrip` and four of the characters
  (`BenchWalkStairs`, `BenchWalkPlatform`, `BenchWalkOnBox`, `BenchStandSlope`). The other walkers differ by 0.25 µm
  at most while they walk alone (3 nm on the flat ground: the last bit of a hit rebuilt with the surface's normal);
  the two moving cars differ from cycles 156 and 205 on (`BenchCarStraight` stops 4.7 mm away, `BenchCarTurn` is
  8 cm away after 90 s of driving).
- `BenchPushedBox` still hops by +0.47 m/s (0.50 before): that hop is the character's PUSH, applied at the box's top
  edge, not a ground contact (fixed on 2027-01-02: [`17-kinematic-character.md`](17-kinematic-character.md) § Pushing a body).
- A recorded drive of a tile-built city (the physics digest of
  [`../scenes/28-physics-digest-and-replay.md`](../scenes/28-physics-digest-and-replay.md)) diverges from the file
  recorded the day before at scene cycle 186 — expected, the contacts changed; a new file recorded on this code
  replays to the same digests on its 983 cycles, with the validation layer loaded and 0 `VUID-`.
- A relief ground: 64 balls dropped on a diamond-square terrain, recorded for 3600 cycles — the 64 asleep at the
  end, none under the ground, 0 `VUID-` with the validation layer loaded. ⚠️ A sanity run only: the bench's ground
  is FLAT, so no before / after exists on a ground with relief (the grid's neighbour queries are unit-tested WITH
  heights in the base).

### On the three OS (2026-12-18)

Windows (MSVC, Release and Debug) and macOS (AppleClang, arm64) build this code without a warning and compute the
same physics as Linux to the bit: the 58 bench stations on every common cycle, and the drive over the city's relief
replayed to the same digests on its 983 cycles — no contact took another branch on another compiler. Run
[`../../rundb/2026-12-18-multi-internal-edges-three-os.md`](../../rundb/2026-12-18-multi-internal-edges-three-os.md).

### Against other engines (their public sources and API references, read 2026-12-18; none was run on these scenes)

| Engine | A sphere or a capsule on a mesh | A box or a convex shape on a mesh |
|---|---|---|
| Jolt Physics (MIT) | `InternalEdgeRemovingCollector` (after P. Terdiman, "Contact generation for meshes"): face contacts at once, the others delayed, deepest first, dropped on voided features. Without it, `ActiveEdges::FixNormal()` alone — the triangle normal on an inactive edge, the generator's normal KEPT on an active one, with no cone test. | The same collector: its hits carry the supporting faces of both shapes. Then the manifolds of a body pair with close normals (cos 5°) are merged and pruned to 4 points (`PhysicsSettings::mUseManifoldReduction`, on by default). |
| NVIDIA PhysX — Unity's built-in 3D physics | Sphere: edge and vertex contacts delayed, kept only on a feature no earlier contact used. Capsule: no such pass, a normal picked per triangle from convex-edge flags. | Patches of triangles whose normals are within 5° are linked, each patch reduced; up to 6 manifolds of 6 points per pair (`GuPersistentContactManifold.h`). |
| Unreal Engine 5, Chaos | `FMeshContactGenerator`: the triangles a shape may overlap are collected with their connectivity, the contacts generated then processed together (normals auto-corrected, an edge or vertex contact too far from a valid normal rejected). | `FContactTriangleCollector`: the edge contacts pruned with the edges of the face contacts, the vertex contacts with the vertices of the face and edge contacts, then the set reduced "to a minimum manifold" (the contacts much shallower than the deepest one removed). |
| This engine | The cone rule, then the two-pass filter: the same family as Jolt's collector and PhysX's sphere path — and applied to a capsule, which PhysX does not do. On an active edge the cone rule is STRICTER than Jolt's `FixNormal()` (a normal outside the cone of the two faces is refused). | (2026-12-18; closed on 2026-12-19 by the merge, `23-manifold-merge.md`) The cone rule alone, triangle by triangle: no contact dropped, none merged, none reduced. **BELOW the three**: a 1 m box at rest on a 1 m grid carries 7 manifolds and 25 points for a contact 4 points describe; dropped flat it tilts by 1° and rests 3 cm aside; pushed 3 cm past a convex edge it can take the normal of a facet 57.5° off its course. |

The gap for boxes was item `per-triangle-manifolds-not-reduced-per-pair` (closed 2026-12-19): the merge of 2026-12-19 puts the engine at
the three's level (`23-manifold-merge.md` § Against other engines); what remains of `mesh-convex-edge-contact-normal`
waited for it.

### Not proven

- Not run on AMD hardware; the engine was not run under a sanitizer (the base's suite was, ASan + UBSan and TSan).
- No before / after on a ground with relief (above). A station on such a ground is an open item of the testbed.
- A mesh whose entity frame scales it non-uniformly keeps the flags of its own space.

### Traps

- HISTORY (fixed 2026-12-18 by the round core, `22-round-core-separation.md`: the ball now rides at its height at
  rest, its vertical velocity 0). **A ROLLING ball read neither "height = radius" nor "vertical velocity 0"** — found
  here, older than this change, NOT fixed by it: the solver turned a sphere's contact anchor with the spinning ball,
  the contact read as separated in the last sub-steps, and the ball rode under its height at rest (3.6 mm at 5 m/s, 7 mm at 10 m/s,
  16 mm at 20 m/s, 28 mm at 40 m/s), ending every cycle with the vertical velocity of the sub-steps of gravity left
  unanswered (−0.0817 m/s at 5 m/s: two; −0.15 m/s at most at 40 m/s). Before this change the ghost contacts carried
  or kicked the ball instead and hid it.
  Item `rolling-ball-rides-lower-with-its-spin` (closed 2026-12-18, `22-round-core-separation.md`); run
  `2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin`.
- **A mechanical-energy census does not see a ghost contact**: a ghost redirects and brakes, it adds no energy. On
  the bench of BEFORE, the largest gain of mechanical energy in one cycle is 0.001 J/kg for `BenchGroundRoll` (kicked
  50 times) and 0 for `BenchMeshBullet` (thrown up at 4.69 m/s). Measure a LANE, a height and a speed against the
  theory.
- **Drop a contact, and something may fall through**: the contact of the triangle that really carries the body is not
  always a face contact (a box on its edge along a grid line). The filter never drops the deepest contact kept aside
  unless a face contact covers it; a full filter judges a triangle alone.
- **The covering must spread through a dropped contact**: around a vertex a ball rolls by, a third triangle answers an
  edge whose far end no face contact covers (base test `TheFilterLeavesOneContactToABallBesideAGridPoint`).
- **A border of a mesh lying flush on the ground is ACTIVE** (a border is the surface's own edge): a body sliding from
  the ground onto such a mesh meets a real edge. Sink the mesh's border under the surface it continues, or make the
  two one mesh.
- **A ridge built from two shapes must share its vertices to the bit**: the mesh joins its triangles by position; a
  ridge whose two rows of vertices differ by a rounding is two borders (both active) instead of one convex edge.
- **A station's lane must be its own, and a difference must be traced to its cause**: before the fix the drifting
  `BenchGroundRoll` ball crossed 10 m of the bench and hit the five stacks at cycle 2510 (the stacks "differ" from
  that cycle on, for that reason alone); the walker of `BenchWalkMeshRamp` walks into `BenchMeshBall` at cycle 2414,
  which rolls into `BenchMeshUpBallTwo` at cycle 3377 (both differ from those cycles on, in both runs' own way).
