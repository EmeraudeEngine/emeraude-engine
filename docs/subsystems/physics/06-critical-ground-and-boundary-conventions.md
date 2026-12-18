## Critical: Ground and Boundary Conventions (Y-UP, Aug 2026)

> [!CRITICAL]
> **The static-collision normal points FROM the body INTO the surface it penetrates.** That is what
> `applyCollisionResponse()` reads (`vn = dot(velocity, normal) > 0` means "moving into the surface")
> and what makes `positionCorrection -= normal * penetration` push the body OUT. It is the opposite
> of a surface's outward normal, hence the deliberate negation of `getNormalAt()` in
> `Scene::accumulateGroundCorrection()`.
>
> **Consequences now that +Y is up:**
> - A GROUND contact normal is `{0,-1,0}` (downward), never `{0,+1,0}`.
> - "Is this surface a floor?" is therefore `normal[Y] < -0.7`, **not** `> +0.7`. Three sites test
>   it (boundary, static entity, `applyCollisionResponse`) and all three are correct as written.
>   ⚠️ HISTORY (2026-12-16): `applyCollisionResponse()` is removed — the world box's walls are solver contacts
>   (`02-physics-specific-rules.md` step 3b), whose manifold normal follows the base contacts' convention (from the
>   body A to the wall B: also INTO the wall). `accumulateBoundaryCorrection()` (the safety net) keeps the convention above.
> - A body is below ground when `position[Y] < groundLevel`; the penetration is
>   `groundLevel - corner[Y]`; a sphere's lowest point is `position[Y] - radius`; clipping out of
>   the ground moves towards **+Y**.
>
> ⚠️ **The ground block is DUPLICATED THREE TIMES** (`clipAboveGround`, `detectGroundCollision`,
> `accumulateGroundCorrection` in `Scene.physics.cpp`) and the corner CHOICE (`minY*`) and the
> penetration ARITHMETIC are ONE decision. The Y-up flip moved the corners and left the subtraction
> reversed, so every airborne body reported a collision — a half-migration that landed INSIDE the
> comment warning against it. Only `accumulateGroundCorrection` is currently wired; the other two
> have no caller today.
>
> **The grounded micro-bounce clamp — it ate the jump (fixed Aug 2026).**
> `MovableTrait::updateSimulation()` zeroes the vertical velocity of a body resting on a stable
> surface, to kill micro-bounces. The test must clamp the **DOWNWARD** velocity, which is
> **NEGATIVE** now that +Y is up: `m_linearVelocity[Y] < 0.0F`. It read `> 0.0F` under Y-down,
> where positive meant sinking — left as it was, it clamped every UPWARD velocity, and since a
> body is still grounded on the very frame it pushes off, **the player's jump was destroyed
> before it could move**: the force was applied, the velocity went positive, and this line zeroed
> it every tick.
> ⚠️⚠️ **Signature to recognise, it is unmistakable**: `velocity[Y]` reads exactly ONE frame's
> worth of impulse instead of an accumulating value (here `cyclesLeft × 0.03`, decreasing with the
> ramp), while the POSITION never moves. That means the velocity is being wiped between frames —
> not that the force is missing. Measured against a healthy jump: velocity accumulates 0.48 → 4.05
> over the 16 push frames, `isGrounded` drops on frame 17, then gravity decays it by exactly
> 9.81/60 per frame.
>
> ⚠️⚠️ **BOUNDARIES CARRY NO CONVENTION.** The world box is `[-boundary, +boundary]³` and
> the walls of step 3b (`NarrowPhase::generateHalfSpace()`) and the safety net
> `accumulateBoundaryCorrection()` treat the three axes identically —
> there is nothing to migrate there, and a Y-sign "fix" applied to them is a regression. The only
> Y-dependent boundary decision is which wall grounds an entity, and it lives in
> `Scene::resolveCollisions()`.

### The world boundaries hold the kinematic characters too (2026-10-31)

The boundary step of `Scene::resolveCollisions()` (clip + bounce until 2026-12-16; since, the walls are solver
contacts and step 7 a position-only safety net) walks the DYNAMIC bodies only, and a kinematic
character (`CharacterController`, the player's capsule) is moved before it, by its own collide and slide. Until
2026-10-31 nothing held a character: it walked through the boundary, and once its capsule was entirely outside, the
physics octree dropped it — `checkEntityLocationInOctrees()` re-files a moved entity with `updateOrInsert()`, which
erases it then fails to insert it outside the root (`OctreeSector::insert()` refuses an element outside its bounds).
The step gathers its bodies from that octree, so the character was never stepped again: frozen, walking back included
(owner report; reproduced on `game-logic`, boundary 100 m: the player stopped at x = 100.28 and S no longer moved it).
- `Scene::insideBoundaries()` now clamps the position the controller reached, axis by axis, so the capsule's world box
  stays in `[-boundary, +boundary]³`: the boundary is a wall, the motion along it is kept (sliding). Measured on
  `game-logic`: the player stops at x = 99.75 (100 − the 0.25 m radius), slides along the wall, walks back.
- The `Capsule` case of `clipInsideBoundaries()` (removed 2026-12-16: no caller) / `accumulateBoundaryCorrection()` (an
  empty `TODO`) now shares the box case: against an axis-aligned plane the capsule's world box touches exactly where the
  capsule does.
- An entity moved ENTIRELY outside by other means (a teleport, a script) left the physics octree silently until
  2026-12-18: next section.

### An entity put entirely outside the world box stays a body: the physics octree's overflow (2026-12-18)

`OctreeSector::insert()` refuses an element whose volume is entirely outside the root, and
`Scene::checkEntityLocationInOctrees()` ignored that answer for the physics octree: a collidable entity put outside
the box (`setNodePosition()`, a game's own `setPosition()`) was in NO sector, and the physics step, which gathers its
bodies from the octree, never met it again — no gravity, no contact, and no trace. Measured on the binary of before
(projet-alpha's `physics-debug`, boundary 500 m, run `2026-12-18-rtx-3070-ti-physics-overflow-and-character-velocity`):
a 1 m ball put at z = 5000 and a barrel put at y = 2000 read the same position and a zero velocity for the 6 s that
follow, awake, with 0 line in the log.

Owner decision (2026-12-18), the rendering octree's own contract: **an overflow**.
- `Scene::m_physicsOctreeOverflow` (a `std::map` keyed by the creation number, guarded by `m_physicsOctreeAccess`)
  holds every collidable entity the physics octree could not file. `checkEntityLocationInOctrees()` puts it there when
  `updateOrInsert()` answers false and takes it out when a later re-file succeeds; the removal paths
  (`removeStaticEntity()`, `Node::SubNodeDeleting`, `onEntityContentModified()` for an entity made non-collidable or
  whose model is withdrawn) erase it from both, like the rendering overflow — a stale entry would keep the entity
  alive; `rebuildPhysicsOctree()` transfers it.
- `Scene::resolveCollisions()` step 1 gathers the overflow's entities with the octree's: bodies like the others
  (creation order), so the world box's walls (step 3b) and the safety net (step 7) bring a MOVING body back inside
  and it is re-filed. They meet no other body while they are out (the pairs come from the sectors); a static entity
  put outside stays in the overflow, inert.
- **Never silent**: one `[Warning]` when an entity leaves the bounds (its name, its position, the boundary), written
  after the lock is released.
- A kinematic character is clamped by its own step (`insideBoundaries()`, above), which runs before the re-file: it
  never reaches the overflow.

Measured after (same scene, same commands, recorded every cycle with `recordNodePhysics()`): the ball and the barrel
are inside the box at the END OF THE CYCLE of the teleport (z = 498.99, y = 499.11: 0 recorded cycle outside), then
fall under gravity (−0.1635 m/s per cycle) and land; the flying character put at x = −3000 stands at x = −499.75; two
warnings, one per body. The physics bench is unchanged by cycle (`collision-debug`, 53 stations, 5400 cycles: 0
differing sample on the 44 stations that are not characters — the characters' velocity changed on purpose the same
day, [`17-kinematic-character.md`](17-kinematic-character.md) § The node's velocity). Windows (MSVC) and macOS
(AppleClang) build it with 0 warning and their bench and replay equal Linux's bit for bit (run
`2026-12-18-multi-overflow-and-character-velocity-three-os`) — with an EMPTY overflow: the teleport itself was run on
Linux only.

Unreal Engine 5 destroys an actor that leaves the world bounds (`KillZ`, `bEnableWorldBoundsChecks`); Unity's PhysX
warns "out of bounds of the broadphase" and the body no longer collides. Here nothing is lost and nothing is
destroyed.
