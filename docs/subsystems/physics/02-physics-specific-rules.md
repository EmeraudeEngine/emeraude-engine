## Physics-Specific Rules

### CRITICAL Coordinate Convention
- **Y-UP mandatory** in all physics calculations
- Gravity: a **VECTOR**, not a signed scalar — `EnvironmentPhysicalProperties::DownDirection{0,-1,0}` scaled by the surface gravity magnitude (`Physics::Gravity::Earth = 9.807`). Read the direction from the environment properties, never hard-code a Y sign
- Jump impulse: POSITIVE Y value (pushes upward)
- Forward thrust: negative Z value

### Entity Types (4 distinct types)
1. **Boundaries**: Game constraints (invisible walls)
2. **Ground**: Hybrid physical surfaces (stability + realism)
3. **StaticEntity**: Static objects with defined mass
4. **Nodes**: Full dynamic entities (via MovableTrait)

### The physics step (physics overhaul P2, 2026-10-01 — `Scene.physics.cpp:resolveCollisions()`)

⚠️ The former two phases (phase 1: each Node pushed out of boundaries / ground / statics and its velocity reflected,
with no torque and a per-tick friction multiplier; phase 2: Node ↔ Node through the old `ConstraintSolver`) are GONE.
Their defects and the measurements that replaced them: `docs/physics-overhaul.md` § 2 and § 6.

ONE pipeline, once per logic cycle, under the physics octree lock.

**The rows** (2026-12-27): what the stages read of an entity — its world frame, its shape, its world box, its surface, its creation number — is
read ONCE per step, in `Scene::m_physicsBodyRows` (one row per body, the row 0 is the static world), and the octree is walked once. Until then each
stage asked the entity again, about ten reads of the frame per body.
- ⚠️ A row is valid as long as nothing moves. Two places move a body inside the step: the lift of the ground recovery (1b: applied once all the bodies
  were judged, then the rows are read again) and the write-back at the end (nothing reads a row after it). A new stage that moves a body reads its
  row again.
- ⚠️ A node that moves calls its components (`move()`), code the step does not own, which may withdraw or replace a collision model: after the lifts
  every row's model is compared with its entity's. A step reads no row of the one before.
- Between two steps the rows say where the last one saw each solid, and nothing else does once it moved or left: `Scene::lastRowOf()` reads them for the places solids leave (below), under
  the lock of the octree. ⚠️ The shape of such a row may be gone: its frame and its box are read, never its model.
- The bodies are ordered by `Algorithms::KeyOrder` on the creation number (base source-tree doc 41); the list of the previous step is corrected in
  place, since a copied `shared_ptr` writes the count of its entity.
- Measured on the three OS (runs `2026-12-27-rtx-3070-ti-physics-reads-each-body-once`, `2026-12-27-apple-m6-…`, `2026-12-27-rtx-3500-ada-…`), the physics identical to the bit on each.
  Processor time of the logic thread per cycle: with 10 000 balls 20 to 29 % less on Linux, 32 to 39 % on macOS, 25 to 29 % on Windows; with 3 000 balls 18 to 22 %, 6 to 9 % and 13 to 17 %.
  ⚠️ A shorter step does not bring images by itself: where a cycle lasts more than 16.7 ms, the thread uses the time for more cycles, and the rendering
  thread, which shares the last cache, may draw a little less: -7 % in one window with 10 000 balls on the i9-14900K, -1 % on the M6, none seen on the i7-13850HX, whose launches
  differ by more than that.
- Unreal Engine 5 (Chaos) and Unity (PhysX, Havok) keep their bodies in arrays of their own from one step to the next, apart from the scene graph. The rows are built again at each
  step: a stated gap (item `physics-static-bodies-rebuilt-every-tick`).

The stages:
1. **Bodies**, every physics-octree element once plus the entities the octree could not file (entirely outside the
   world box: `m_physicsOctreeOverflow`, `06-critical-ground-and-boundary-conventions.md`), sorted by
   `AbstractEntity::creationNumber()`; index 0 is the static world (ground, static entities). A movable Node is DYNAMIC (asleep when paused); a non-movable Node is KINEMATIC
   (infinite mass, the velocity of its own motion between two cycles — what rests on it is carried).
2. **Pairs** from `OctreeSector::forEachSector()`'s pairing contract (owned × owned, owned × inherited, each pair once,
   NO dedup set), in canonical order (A = the lower creation number), AABB pre-filter, then
   `Physics::NarrowPhase::generate()` → a base `Space3D::ContactManifold` (normal A → B). A sleeping body touched by an
   active one — or by a MOVING kinematic one (a platform, a character, faster than 1 mm/s) — wakes; the rest of its
   island wakes at step 1c of the next step. A body ↔ TRIANGLE MESH pair gives one manifold per triangle met
   (one-sided — `18-triangle-mesh-statics.md`), each judged on the surface it belongs to: the internal-edge rule,
   `21-internal-edges.md` (2026-12-18; a round body's manifolds on one mesh are judged together, so fewer may come out);
   then those within 5° of one another are ONE manifold of up to 4 points (2026-12-19, `23-manifold-merge.md`).
   **What a pair reads is computed once per step** (2026-12-26, owner decision): the world box, the creation number and the
   row of each entity go in `Scene::m_physicsPairSides`, in the order of the candidates; the box test comes first, on
   that array. Until then each pair looked its two bodies up in a hash map and computed their world frames and boxes again:
   60 ms per step with 10 000 moving balls, 258 ms once they had spread (6.7 million pairs for 5100 boxes that meet). Nothing moves
   during step 2, so the box is the one each pair computed, and the pairs keep their order: `physics-bench.py` gives the same file to
   the byte, 58 stations × 1800 cycles.
   **The boxes are compared eight at a time** (2026-12-27, owner decision): `Physics::BoxColumns` keeps the same boxes in groups of
   eight, one column per coordinate, and compares a box with a whole group through `Base::Math::SIMD::Float8` (SSE on x86-64, NEON on
   arm64). Nearly every pair is rejected there: 17.7 → 1.7 ms for 6.5 million pairs (GCC, i9-14900K). It is a FILTER, with
   twice the margin: what it keeps goes through the exact test as before, in the same order, so the physics is identical.
   ⚠️ Compare with the exact margin in the filter and drop the exact test, and the last bit changes: the margin is carried by the body
   created first, not by the one that asks. ⚠️ Not a plain loop left to the compiler: MSVC did not vectorize it (run
   `2026-12-27-multi-broad-phase-trial-compilers`).
   Known gap: two bodies nearer than the margin (0.02 m) which do not touch, each contained in its own sector on both sides of a border,
   are not compared: their contact is not asked ahead of time (1 pair out of 4974, 10 000 balls, step 900).
   A pair without a SOLVED body (one the solver moves, awake or asleep) is skipped, and a sector without one costs no box: a
   city holds thousands of static meshes (2026-10-28: `city` at side 128, 2669 of them, logic thread 100 % → 41 %). Without an
   active body nor a moving kinematic one in the scene, the step skips its pairs altogether.
   ⚠️ The box array relies on the walk of `forEachSector()` (made once, at step 1, which keeps the counts of each sector and the row of each element):
   the inherited candidates of a sector are the ones its ancestors saw, in the same order. ⚠️ The active / asleep test stays LIVE, per pair: a pair can wake a body that a later one meets.
   **Two bodies held together by a joint** (2026-12-30, [`24-joints.md`](24-joints.md)) are no pair, unless their joint says so; what a pair wakes, wakes what is joined to it.
1c. **Islands wake as a whole** (P5, 2026-10-02): a body woken since the last step (a contact, a push, a force, a move)
   wakes every body that fell asleep with the same island key.
1b. **Ground recovery** (2026-10-02): a dynamic body whose centre is UNDER the ground — the height on the rendered
   triangle vertically under its centre (`NarrowPhase::heightOverGround()`) is negative: it crossed the surface within
   one step — is put back ON it before any contact: the bottom of its world box onto that surface, its approaching
   velocity bounced off the triangle's normal with the pair's restitution. The ground is the top of a solid.
3. **Ground**: `GroundLevelInterface::visitTriangles()` under every active body — its RENDERED triangles, one manifold
   per triangle (keys: creation number, `GroundKey`, triangle feature id + 1), through
   `NarrowPhase::generateGround()`: ONE-SIDED — a manifold whose normal would push the body down is dropped.
   Each triangle comes with its SURROUNDINGS (`GroundTriangleVisitor::onTriangle(triangle, featureId, surroundings)`)
   and its manifold is judged on the surface (2026-12-18, `21-internal-edges.md`): a normal the surface does not
   carry at that point — the near edge of the triangle AHEAD of a rolling or sliding body — becomes the face normal,
   and a ROUND body's manifolds are judged together (`GroundContactCollector`'s filter, flushed after the visit): the
   edge contact beside the face the body rests on is dropped. The body's ground manifolds within 5° are then merged
   into one (2026-12-19, `23-manifold-merge.md`). ⚠️ Until 2026-12-18 nothing was done: on FLAT ground a ball
   rolling at 5 m/s was kicked, braked and deflected at the cell sides, and a box sliding from 8 m/s stopped after
   5.6 m instead of 23 m (`21-internal-edges.md` § Measured).
   **One visit for 1b and 3** (2026-12-27): both read the triangles of the same region, so the recovery collects the contacts too
   (`GroundVisitorPair`, `PhysicsBodyRow::hasGroundContacts`). Step 3 is left with the bodies 1b lifted and those a pair just woke. The manifolds
   are sorted by key before the solver, so where they were made does not matter.
3b. **The world box** (2026-12-16, owner decision): its six walls are HALF-SPACES of the static world, met by the
   solver like the ground — `NarrowPhase::generateHalfSpace()` (base `Contacts/HalfSpace.hpp`) for every active body
   whose world box comes within the speculative margin of a wall (keys: creation number, `BoundaryKey`, wall 1-6); the
   ground's default material (μ 1, e 0, combined with the body's). A body resting on the world's FLOOR grounds with
   `GroundedSource::Boundary`; a body striking a wall reports an impact like any contact. A FAST body meets the walls in
   step 4b like the ground (`NarrowPhase::sweepHalfSpace()`: its point nearest the solid reaches the plane).
   ⚠️ Without that sweep (a first version), the safety net of step 7 put a fast body back ON the wall with its velocity,
   and the solver took the whole impact on a box's four corners in one step: `collision-debug`'s BenchBulletBox,
   face-on at 40 m/s, left spinning at 10 rad/s with a 1.5 m/s lateral drift (the same box landing at 42 m/s on the
   ground, swept, does not turn: 0.04 rad/s). With it, the three bullets bounce in the same step as before, 5 mm short
   of the wall, without a spin; the 46 other stations of `physics-bench` are identical to the cycle.
   ⚠️ Until then the walls were only a clip AFTER the solver that also bounced the body with its OWN restitution and no
   friction, at every step: a pile the solver pushed against a wall gained energy there each step and never slept —
   `balls-of-steel` balls=1000: 544 balls still awake after 90 s, every one within 3 m of a wall (351 against it); with
   the walls in the solver (and in step 4b) 5 at 90 s and 1 at 240 s, rolling down the groove between a wall and a
   slope steeper than 45° (engine `docs/rundb/2026-12-16-rtx-3070-ti-world-box-walls-sleep.md`).
   ⚠️ The last ball of that census spins at 0.17 rad/s about the wall's normal, constant over 10 s, over the 0.05 rad/s
   sleep threshold, although its angular drag (0.5 per cycle) would stop a free spin in a few cycles. It ROLLS down the groove
   between the wall and the slope, about the line through its two contacts (reproduced 2026-12-17, projet-alpha
   `collision-debug` stations `BenchGrooveBallA/B/C`), at the terminal speed where the viscous angular drag balances
   gravity: no rolling resistance stops it — engine item `ball-against-a-wall-keeps-spinning-and-never-sleeps` (the run
   file's "no torsional friction" was wrong; the item closed 2026-12-17). Since engine 3f762c77 (2026-12-17) the solver has a
   rolling resistance and `Actor::Ball` an angular drag of 0.01 instead of 0.5: the three groove stations sleep (doc 20
   § The rolling resistance).
4. **Solve**: manifolds sorted by key, `Physics::SoftStepSolver::step()` (4 sub-steps: gravity, warm start, soft solve,
   integrate, relax; restitution 4 passes; impulses cached by feature id). What the characters push is solved there too, after the
   joints and before the contacts (`SoftStepSolver::Drive`, doc 17 § Pushing a body). The contact of a pair:
   `ContactProperties::combine()` — friction = √(μA μB), restitution = max(eA, eB), rolling resistance = max; the
   ground's and the walls' default contact is μ 1, e 0 (doc 20). The rolling resistance is solved per manifold after
   its points (doc 20 § The rolling resistance). Both passes (the soft solve and the relax) solve the normal, the
   friction and the rolling resistance: Box2D v3.1's structure. Box2D v3.2 split them — a soft push of the normal only,
   then the friction in the rigid relax (item `soft-step-solver-box2d-3-2-push-and-relax`, not ranked).
   ⚠️ **A point's separation is followed through the sub-steps by each side's CORE, turned with its body**
   (`SoftStepSolver::solveContacts()`, owner 2026-12-18): a round side's core point under the contact (a sphere's
   centre, the closest point of a capsule's segment — `NarrowPhase::roundShape()`), the contact point itself for any
   other side, so a box's corner still turns with the box; the lever arms stay the contact anchors. Doc 22
   (`22-round-core-separation.md`). HISTORY: before 2026-12-18 every anchor turned with its body, and a rolling ball
   rode under its height at rest (3.6 mm at 5 m/s, 28 mm at 40 m/s).
4b. **Continuous collision** (P5, 2026-10-02): a dynamic body that moved more than half its core size in the step
   (`NarrowPhase::coreRadius()`: a sphere's or a capsule's radius, a box's smallest half extent, 0 for a point) sweeps
   ITSELF along its motion (`NarrowPhase::sweepCore()`: a sphere, a capsule, a point's ray, a BOX by its faces, edges
   and corners — base `castBox()`, GJK, decision 14) against the ground triangles (one-sided: a triangle met from under
   it stops nothing; the hit's normal is the one the surface carries there — `NarrowPhase::acceptGroundHit()`,
   `acceptMeshHit()` for a mesh, `21-internal-edges.md`), the static, kinematic and sleeping bodies, and the OTHER DYNAMIC BODIES at their end-of-step pose
   (translated; decision 14, Box2D v3's "bullet" method for every fast body — found through a one-axis sweep and prune
   along X, a total order). The obstacles that are not dynamic are in a list of their own (2026-12-27): until then each fast
   body walked ALL the obstacles to skip the dynamic ones (17 % of the logic thread with 10 000 balls). **Nothing is prepared without a fast body**
   (2026-12-27): the fast ones are found first, then the obstacles are described; the dynamic ones ordered by `KeyOrder::keyOf()` of their lowest X,
   both lists compared eight boxes at a time by `Physics::BoxColumns` (margin 0, the same answer as the scalar test). Known limit: the list of the
   fixed ones is still compared whole by each fast body.
   ONLY A CROSSING is stopped — the body's centre ending the step on the far side of the surface
   met: it is put back 5 mm short of the contact and its approaching velocity bounces off the hit normal with the pair's
   restitution — against a dynamic body the RELATIVE velocity, an impulse shared by the two masses (momentum kept) — so
   the next step's contact adds nothing. A body ending on the near side (sliding along a wall, or sinking less than its
   centre — up to its radius into a thin wall) is the contacts' business.
   ⚠️ **The sweep REPORTS the impact itself** (2026-10-07): mass × approach speed / step above 0.05 m/s, for the swept
   body and for a dynamic body it met — the contacts' formula and threshold, step 6. Since the next step's contact sees a
   body LEAVING, nothing else reports it: until then a fast body met its first obstacles silently and only "hit" once
   slow enough for a plain contact (projet-alpha's canon shell, 1000 m/s, exploded at the end of its bounces). Motion is
   unchanged by this: only `NodeCollision` is added.
5. **Write back** the dynamic bodies (velocities, `moveFromPhysics()`, `rotateFromPhysics()` with a WORLD axis), then
   the impacts (an approach above 0.05 m/s) are COLLECTED and the grounded state set from the manifolds (a contact
   within ~45° of gravity), then the **world boundaries' safety net** (step 7): a body found more than the speculative
   margin past a wall anyway (it started the step there, or was moved there by other means: the contacts of step 3b and
   the sweep of step 4b hold the others) is moved back onto it, its POSITION only — its velocity into the wall is the
   wall contact's business at the next step (2026-12-16; before, the clip + bounce described in step 3b's warning).
   ⚠️ **An impact is measured per PAIR of entities, along the pair's RESULTANT impulse** (2026-10-28): the manifolds of
   one pair (the bodies and their keys — the static world is one body for the ground and every static entity), each
   normal weighted by its points' impulses, the approach = the largest −(resultant direction · the point's pre-solve
   relative velocity, `SoftStepSolver::Point::relativeVelocityVector`); one impact per pair and body. Measured along
   each manifold's own normal, a box meeting a thin FACETED shape (an octagonal lamp post: FACET normals at its convex
   edges, the internal-edge correction) read 2.9 m/s out of a 7.5 m/s dead stop — a car's crash was silent depending
   on the facet met (projet-alpha, city). After: 7.6 / 6.5 / 7.6 / 7.0 m/s reported for 7.5 / 6.4 / 7.5 / 7.0 m/s at
   four lateral offsets. The motion is unchanged: only the reported speed. Since 2026-12-18 the two triangles that
   OWN the facing edge keep the box's normal (`21-internal-edges.md`); the same facets' other triangles still answer
   their facet normal, so the measure per pair stays necessary — what is left of engine item
   `mesh-convex-edge-contact-normal` (unblocked since the merge of 2026-12-19, `23-manifold-merge.md`).
8. **Islands and sleep** (P5, decision 13): a union-find over the step's contacts links the awake dynamic bodies (the
   static world and the kinematic bodies do not link), rebuilt EVERY step (Jolt's `IslandBuilder`, Bullet's
   `btSimulationIslandManager`). A body is slow below 5 cm/s and 0.05 rad/s; an island whose bodies have ALL been slow
   for 30 steps (0.5 s) sleeps as a whole — velocities zeroed, `pauseSimulation(true)`, each body keyed by the island's
   lowest creation number (`MovableTrait::sleepIsland()`). On ANY support: a box on a box sleeps (before, a body slept
   only on the ground or the world floor, alone, `MovableTrait::checkSimulationInertia()` — removed). A sleeping body is
   solid and still: the solver treats it as infinite mass. What holds it may go away while it sleeps: § The places solids leave.
6. After the lock is released, `Scene::processLogics()` relocates the moved entities in the octrees, then EMITS the
   impacts (`MovableTrait::onCollision()` → `NodeCollision`) in manifold order. ⚠️ Never emit them inside the step: it
   holds `m_physicsOctreeAccess` (a plain `std::mutex`), and a handler that creates or removes an entity would take it
   again (fixed 2026-10-02; no handler did yet — they all defer).

A collidable body's gravity and motion happen in the step; `MovableTrait::updateSimulation(env, integratedByScene)`
only applies the drag to it (a body without a collision model still integrates itself).

### The places solids leave (2026-12-31, `Scenes::LeftPlaces`)

A sleeping body is in no contact: nothing of the step tells it that what held it is gone. Until that day a pile whose lowest box was removed stayed up in the air, asleep.
Owner decisions: every support that goes away, by the place it leaves; a character that is frozen keeps what lies on it.

- **Who leaves a place**, noted under the lock of the octree, from any thread:

| What happens | Where it is seen | What is noted |
|---|---|---|
| A node or a static entity leaves the scene | `Node::SubNodeDeleting`, `removeStaticEntity()` | the box the last step saw |
| It is no longer solid, or its shape is withdrawn | `onEntityContentModified()` | the same |
| It has another shape or another size | `onEntityContentModified()`, `changeShape()`; a character's capsule in the step | the box of the shape it had. Itself too: a crate that shrinks falls |
| A static entity is moved, turned or rescaled | `processLogics()`, `changePlace()` | its shape at the old place AND at the new one: it has no speed the step could read |
| A platform (a node the solver does not move) moved or turned since the last step | the same | its shape at the old place |
| A character walked more than 2 cm in the step | the characters of the step | the same. Slower, it is still in touch and the pairs wake what it touches |
| The ground is another one | `setGroundLevel()` | everything: whatever sleeps wakes up |

- **Who wakes up**: at the start of the next step, before the rows are read, the sleeping bodies closer than the margin of the contacts (2 cm) to the shape at that place, or to its box when the
  shape is no longer known. The rest of their island follows at once (1c). A close neighbour that touched nothing may wake for nothing: it sleeps again after 0.5 s.
  Not concerned: a body joined to what left, unless their joint lets them touch; the dead for a living character.
- **A parked vehicle** touches its road by its wheels alone, which are casts, not solids: its wheels are tested against the same places ([`19-wheeled-vehicle.md`](19-wheeled-vehicle.md)).
- A body the solver moves needs nothing when it moves: what touches it fell asleep with it and wakes up with it.
- `AbstractEntity::setLeavingUnnoticed(true)`: one that leaves without waking anything. The bodies of a frozen character carry it ([`../scenes/33-ragdolls.md`](../scenes/33-ragdolls.md)).
- **Cost**: nothing as long as nothing leaves, a query of the octree for each place otherwise. At most 4096 places wait for a step; beyond, everything wakes up.
- **Proof**: row 14 of the physics bench of `projet-alpha`, run `2026-12-31-rtx-3070-ti-sleeping-bodies-lose-their-support`. The 73 stations of before are identical to the bit.
- **Known gaps**: a static entity CREATED against a sleeping body, or made solid there, does not wake it; a shape replaced by another one with exactly the same box is not seen;
  a skin whose collision shape follows its clip (`refreshCollisionBoundaries()`) tells nobody.
- **Against the references**: PhysX wakes what touched a removed actor (`PxScene::removeActor()`, `wakeOnLostTouch`), Box2D 3 has `b2Body_WakeTouching()`. Unity's manual warns that a collider without
  a rigid body, moved by its transform, may leave a sleeping one where it is, and asks the script to wake it (`Rigidbody.WakeUp`). A user of Unreal Engine 5.1 reports the same of a body whose support is removed,
  with no official answer found. Here the three cases are the engine's.
  <https://docs.nvidia.com/gameworks/content/gameworkslibrary/physx/apireference/3.3.4/files/classPxScene.html>, <https://box2d.org/documentation/group__body.html>,
  <https://docs.unity3d.com/cn/2022.3/Manual/RigidbodiesOverview.html>,
  <https://forums.unrealengine.com/t/why-does-a-capsule-rigid-body-stays-floating-when-bodies-below-it-are-removed-it-should-fall-with-gravity/829629>

**Determinism**: Linux 5 launches bit-identical on every cycle of every bench station (2026-10-01); the other OS:
`docs/physics-overhaul.md` § 6.

**Known P2 limits** (P3: oriented boxes): an AABB model collides as its WORLD envelope; a box with rotation physics
that tilts gets no restoring torque (a box dropped flat rests tilted 5°, one dropped on an edge stays on it).
