## Kinematic character controller (physics overhaul P4, 2026-10-02)

Owner decisions: `docs/physics-overhaul.md` § 1.9. Code: `Physics/CharacterController.hpp/.cpp` (the algorithm, behind
`Physics::CharacterWorldInterface`), `Scenes/Component/CharacterController.hpp/.cpp` (the component),
`Scene::resolveCollisions()` step 0 (the scene's world queries, `SceneCharacterWorld`).

### Use

```cpp
node->componentBuilder< Component::CharacterController >("Character").setup([] (Component::CharacterController & character) {
	character.controller().setSize(0.3F, 1.8F);                 // radius, height feet to head
	character.controller().setStepHeight(0.35F);
}).build();

character->controller().setWantedVelocity(direction * walkSpeed); // each tick, from the input or the AI
character->controller().jump(5.0F);                               // a launch speed, only when grounded
```

- `velocity()` is what the character DOES, `wantedVelocity()` what it was asked (2026-12-29): one a crowd pushes about has a
  velocity and wants none, one that walks into a wall wants and does not move.
- The node is MOVED, not simulated: its `MovableTrait` forces and gravity are not used, and its linear velocity is
  never integrated — since 2026-12-18 it MIRRORS the motion the controller achieved (§ The node's velocity). Its feet
  are its origin.
- The entity takes a capsule collision model (`controller().localCapsule()`) and is collidable whatever its mass. It is a
  KINEMATIC body for the solver: infinite mass, the velocity of its motion — dynamic bodies meet it as a moving solid, its own
  walk towards them left out (§ Pushing a body).
- The capsule model follows the controller's size: set at the link, rebuilt by the physics step when `setSize()` changed
  it later (a crouch). The rebuild's content notification is deferred past the step's lock (it deadlocked the logic
  thread, 2026-10-07 — `caution-points.md`).
- `setCollisionModel(nullptr)` WITHDRAWS the body: the entity leaves the physics octree, the character is no longer
  stepped, the node no longer integrates itself (it stays where it was, no gravity), and neither the link nor the step
  gives it a capsule back until a model is set again (`AbstractEntity::isCollisionModelWithdrawn()`). A corpse that
  must still lie on the ground keeps a body: shrink it with `setSize()` instead (projet-alpha's paladin).
- Events, notified after the physics step (outside its lock): `Landed` (data: the fall speed, float m/s — fall damage),
  `LeftGround`, `HitWall`, `Struck` (2026-11-21; data: `Physics::CharacterController::Strike` — § Struck by a dynamic
  body). `MovableTrait::isGrounded()` / `groundedSource()` are kept up to date for existing code.
- Console / MCP: `setCharacterVelocity(name, x, y, z)`, `characterJump(name, speed)`; `getNodePhysics()` adds a
  `character` object (grounded, velocity, groundNormal, supportKey).

### One step

1. Out of what overlaps the capsule INFLATED BY THE SKIN (1 cm): a platform rising into it, a solid put on it — and back
   to a skin width from what it touches. Dynamic bodies never push a character.
2. Velocities: on the ground the wanted horizontal velocity is taken at once and follows the ground plane (a walkable
   slope keeps the horizontal speed), plus the support's velocity (a moving platform); in the air it is blended by the
   air control and gravity applies; a jump is a launch speed.
3. Collide and slide (4 iterations at most): the capsule is swept, stops a skin before the first obstacle and slides —
   along a walkable surface; a wall or a slope too steep only blocks HORIZONTALLY (never a ramp to climb); a ceiling
   stops a rise; a dynamic body hit is pushed (§ Pushing a body).
4. Step-up against a low obstacle: up by the step height (headroom-tested), forward, down onto it. The capsule's rounded
   bottom usually lands on the step's EDGE (a leaning normal): a 5 mm vertical probe just past the edge accepts it when
   the step's top is walkable, and a step just climbed keeps the character grounded — the next steps climb on until its
   axis is over the step (the stair walk of PhysX's and Jolt's controllers).
5. Ground probe: a sweep down by the snap distance (0.3 m) when it was grounded, a skin otherwise. A walkable hit grounds
   it and snaps it down (stairs and slopes down stay grounded); a steep hit is accepted when it is a step's edge with a
   walkable top, else a half-radius probe looks for the floor under the character (a walker standing against a 50°
   ramp stays grounded).

**The normals it reads are the surface's** (2026-12-18, [`21-internal-edges.md`](21-internal-edges.md)): every sweep
(`SceneCharacterWorld::sweep()`: the slide, the step-up, the ground probe) and the depenetration
(`penetrationCorrection()`) judge a hit or a contact on the ground or on a mesh against the triangle's surroundings.
A hit on the near edge of a triangle of a FLAT run answers the face normal, so the walkable test and the slide plane
never read a leaning normal where the surface is flat; a REAL edge (a step's nose, a ridge) keeps its leaning normal,
and step 4's edge handling still applies. Measured on `collision-debug`: the walkers' trajectories move by 0.25 µm at
most (3 nm on the flat ground) — the rule changes nothing a walker could feel there, it removes the dependence on
which triangle the sweep met first.

### Pushing a body (2027-01-02)

Owner decisions: a body is pushed AT ITS CENTRE OF MASS, adjustable per character, and brought to the CHARACTER'S OWN SPEED, never past it, with a bounded force.

- `setPushForce(newtons)` (300 by default, 0 = it pushes nothing): the LARGEST force, shared by all the bodies of one step. A light body takes less; one whose
  friction holds more (100 kg on a friction of 0.7: 690 N) does not move.
- `setPushHeight(height)`, in [-1, 1]: 0 at the centre of mass (default), 1 at the top of the body, -1 at its bottom. Only the height is set: the push stays aside of
  the centre as the contact is, so a body pushed off its middle turns. What is taller than it is stable still tips at 0: the physics decides, not the contact point.
- **The controller asks, the solver pushes.** `CharacterWorldInterface::push()` only records a `SoftStepSolver::Drive`: a motor that brings the point pushed to the
  character's speed along the push, never past it, with at most the force. It is solved in every sub-step, after the joints and before the contacts, warm-started
  like them: the friction, a wall, a hinge and the body behind are all counted. An impulse given once per step was tried first and did worse on both ends: 5 N·s beat
  the friction of one sub-step and a crate of 100 kg crept (7.5 cm in 55 s), a crate of 10 kg lost its friction's share of the speed (0.88 m/s behind a walker at 1 m/s).

Four things the code must keep together:
1. **The sweep's hit point is no place to push.** A vertical capsule touches a vertical face along a segment, and the sweep answers one of its ends: 0.31 m on most
   steps, the top edge of the box on one. A push up there made the box hop.
2. **The solver must not push a second time.** The character has already moved when the solver runs; met with the velocity of its walk, an infinite mass pushed the
   body without limit and with the restitution of the pair: a crate of 100 kg was carried 0.65 m, a wardrobe pushed at its centre fell, a first contact threw the body at 1.5
   times the walk. `SoftStepSolver::Manifold::ignoredApproach` leaves the character's HORIZONTAL motion towards the body out of their contact (its speed, its
   advance through the sub-steps, the restitution). What is left in: the body's own motion (a car still stops on the character and bounces), the character's fall
   on a body, the friction.
3. **The character follows what it pushes.** The body moves AFTER it in the same step. The character keeps the whole skin from a body that stays, `FollowSkinWidth` (1 mm)
   from one that leaves it the rest, else it stops one step out of four. And a character that pushed at the last step looks for the body a skin further than it
   walks: one that slides well was just out of reach every second step.
4. **One hit, one event.** The solver no longer sees the hit, so the push reports it (`NodeCollision`, the unit and the threshold of a contact's, the push force at most):
   once, when the character ARRIVES on a body (`Push::isArriving`), from the motion it really had. Taken from the speed it wants, leaning on what it cannot move would
   report a hit at every step. What comes AT the character strikes through their contact, which reports it alone.

The reference: Unreal Engine 5 limits the push to the speed of the player and moves its point by a factor of the body's height (`bScalePushForceToVelocity`,
`PushForcePointZOffsetFactor`); Unity's `CharacterController` pushes nothing by itself, its documented script sets the body's horizontal velocity; Jolt's `CharacterVirtual` has a
bounded strength (100 N by default). Equal to Unreal on both settings.

Measured (`collision-debug`, rows 6 and 15, run `2027-01-02-rtx-3070-ti-pushed-bodies`):

| `BenchPushedBox`, 10 kg, a walker at 1 m/s | Before | After |
|---|---|---|
| Largest tilt | 1.49° | 0.02° |
| Rise of the box | 1.7 cm | 0 |
| Speed of the box while they touch | 0.11 to 1.63 m/s, in bursts | 1.000 m/s |
| Speed of the walker behind it | 0.39 to 1.00 m/s | 1.000 m/s |

| Row 15 | After |
|---|---|
| 100 kg (the ground holds 693 N) | does not move: under 0.1 mm in 55 s |
| 40 kg (the ground holds 277 N of the 300) | reaches 1 m/s in 1.7 s, then a wall: both stop, without a shiver |
| A walker at 4 m/s | the box at 4.00 m/s, never over |
| A wardrobe of 2 m, pushed at its centre, then at its top | slides upright (0.00°); falls away from the walker |
| Two boxes one after the other | flat, both at 1 m/s |
| A door of 20 kg on its hinge | opens before the walker, who is slowed for a sixth of a second |

Not modelled: the character's WEIGHT on a dynamic body it stands on (Unreal's `StandingDownwardForceScale`).

### The node's velocity mirrors the motion achieved (2026-12-18)

Until 2026-12-18 a character's node read a ZERO velocity while it walked or flew (`MovableTrait::linearVelocity()`,
`Node::getWorldVelocity()`, the top-level `linearVelocity` of `getNodePhysics()`): only the controller knew its
motion, and every reader of a node's velocity saw a still node. The engine's readers, all through
`Component::Abstract::getWorldVelocity()` (the node's velocity, composed with its parents'):
- `Component::Microphone` → `Audio::HardwareOutput::updateDeviceFromCoordinates()`: the OpenAL listener's
  `AL_VELOCITY` (the listener's Doppler);
- `Component::SoundEmitter::updateSource()`, with its velocity distortion enabled → `Audio::Source::setVelocity()`
  (the source's Doppler);
- `Component::Camera` → its render target's view (`ViewMatrices*UBO::updateViewCoordinates()`: the view's velocity);
- the light emitters → their shadow maps' views;
- a game's own readers (`linearVelocity()`, `linearSpeed()`, `getWorldVelocity()`).

Owner decision (2026-12-18): the node's velocity is **the motion achieved**, written by the scene after the
controller's step (`Scene::resolveCollisions()` step 0):

`velocity = (position reached − position at the start of the step) × 60`

- What the character DID, not what it wanted: zero against a wall, the platform's motion on a platform, the fall of
  a walker that left a ledge. `controller().velocity()` (the `character.velocity` of `getNodePhysics()`) stays the
  controller's own velocity.
- Measured from where the step started INSIDE the world box (`insideBoundaries()` of the start): the way back of a
  character put outside the box is a correction, not a motion — a teleport to x = −3000 reads a velocity of exactly 0.
  A teleport between two steps is not a motion either (the start is read at the step).
- Written with `MovableTrait::setKinematicLinearVelocity()`: no `onImpulse()`, the pause flag is left alone. Nothing
  integrates it: a character is a kinematic body (`isSolvedBody()` is false), whose solver velocity comes from its
  positions as before.
- A character that is no body any more (made non-collidable — a driver seated in a vehicle —, its model withdrawn, not
  movable) is not stepped: `Node::onProcessLogics()` zeroes the mirror at its next cycle, else it would say for ever
  that the character still moves.
- ⚠️ The node's own force pipeline still runs on it between two steps (`Node::onProcessLogics()`: the scene's
  modifiers, the air drag of `updateSimulation()`): a CHILD node reading its parent's velocity in the next cycle
  (`getWorldVelocity()`: a head carrying the camera and the microphone) reads the mirror less one cycle of drag
  (of the order of 0.1 % at 10 m/s for a body of 80 kg and 0.7 m² — computed from the drag law, not measured) plus
  one cycle of a modifier's acceleration. The end-of-cycle readers (the recorder,
  the digest, the console) read it exact. Before, a modifier's force piled up in that velocity without limit.
- ⚠️ It is a per-cycle difference of positions, so what the controller does in ONE cycle shows as a speed: a step-up
  of 26 cm done in one cycle reads +15.8 m/s for that cycle (`BenchWalkMeshRamp`, bench cycle 2382); a 0.29 m stair
  starts with one cycle at +3.36 m/s, then keeps rising for 21 more cycles, from 1.95 m/s down to 0 (`BenchWalkStairs`).
  Unreal's walking `Velocity` is horizontal on the ground (its vertical part is removed while walking), and both
  Unreal and Unity take the audio listener's velocity from its transform, per frame: the same one-cycle values.
- ⚠️ Its resolution is the position's: one ulp of the coordinate × 60. A walker at 1 m/s reads 0.999985 up to
  x = 64 m and 1.000214 beyond; a character standing on a slope whose height cycles over three values one ulp apart
  reads ± 0.7 to 1.4 · 10⁻⁵ m/s, never exactly 0 (`BenchStandSlope`: a position written every cycle, so an octree
  re-file every cycle too — a behaviour of before, which the mirror makes visible).
- ⚠️ The physics digest hashes it (`28-physics-digest-and-replay.md`): a replay file recorded before 2026-12-18
  differs from this build as soon as a character moves.

Measured (`collision-debug`, the bench of 90 s recorded every cycle, against the run of the day before — run
`2026-12-18-rtx-3070-ti-physics-overflow-and-character-velocity`): the 9 character stations differ, in
`linearVelocity` ONLY; position, orientation, angular velocity and sleep flag are identical on the 53 stations over
the 5400 cycles — nothing moves a character twice. On the three OS (run
`2026-12-18-multi-overflow-and-character-velocity-three-os`, the pushed heads): that bench is identical per station,
per cycle and per field on Linux (GCC), Windows (MSVC) and macOS arm64 (AppleClang) — 286 200 common samples between
Linux and macOS, 281 642 with Windows, 0 differing — so the mirrored velocity has the same bits on the three.

| Station | Before | After |
|---|---|---|
| `BenchWalkFlat`, wants 1 m/s for ever | 0 | 1 m/s (0.99998, then 1.0002 past x = 64 m) for 3523 cycles, then exactly 0 for the 1877 that follow: it stands against the world box's wall (x = 99.70) and still WANTS 1 m/s |
| `BenchWalkPlatform`, carried, wants 0 | 0 | the platform's motion: 2.13 to 2.27 m/s while it moves, exactly 0 while it pauses |
| `BenchWalkSteep`, against a 50° ramp | 0 | 1 m/s for the 109 cycles of the approach, then 2.8 · 10⁻⁷ m/s (median): its height moves by an ulp |
| `BenchWalkOnBox`, standing | 0 | exactly 0, 5400 cycles |
| `BenchStandSlope`, standing on a 30° ramp | 0 | ± 0.7 to 1.4 · 10⁻⁵ m/s, every cycle |
| `BenchWalkRamp`, off the ramp's end | 0 | the fall, −0.1635 m/s more each cycle down to −7.36 m/s |

Runtime checks of the same day, on the final binary: the bench again (identical to the first run of the change on
the 53 stations), and a downstream testbed's city (window-less, keys injected): the player's node reads 1.40 m/s
while walking; stepping into a car WHILE walking, exactly 0 at the next read (0.1 s later) and while the car drives at
12 m/s; stepped out, 1.40 m/s again, then exactly 0 once stopped.

Not covered — a seated driver reads 0 while its vehicle moves (its node is placed at the seat each cycle, it is no
body): its listener has no Doppler. Unreal and Unity derive the listener's velocity from its transform, so they have
it.

### Struck by a dynamic body (2026-11-21)

A dynamic body that runs into a character stops on it (a character is never pushed, decision 9.4) and, until
2026-11-21, only the BODY was told (`NodeCollision`, its own impact): a game could not hurt what a car runs into.
Now the character is told too — `Component::CharacterController::Struck`, data `Physics::CharacterController::Strike`:

| Field | Meaning |
|---|---|
| `speed` | the BODY's own speed toward the character, m/s: the pair's approach LESS the character's own motion toward the body. A character that runs into a parked body is not struck; one that flees a car is struck at the car's speed |
| `mass` | the body's mass, kg — a consumer weighs a thrown ball against a car with it |

- Where it is found: the solver's impact step (`Scene::resolveCollisions()` step 6, the pair's approach along its
  resultant impulse, above `ImpactSpeedThreshold`), and the continuous step (4) for a body the sweep stopped on the
  character before it crossed it. Recorded on the controller (`reportStrike()`: the hardest of the step, the largest
  speed × mass; a value that is not finite or not positive is refused), emitted with the other events after the step.
- The SIMULATION is unchanged: the code reads the solver's state and writes the character's event record. The physics
  bench stays bit-identical run to run (`collision-debug`, 49 stations, 3 launches, 98 fields: 0 differing sample).
- ONE event per collision: the solver takes the body's whole approach in the step of the hit; the next step sees a
  body at rest against the character, under the threshold a consumer cares about.
- ⚠️ The body's REBOUND is the pair's restitution, the LARGER of the two: a character whose contact says 0.8 throws a
  car back at three quarters of its speed (measured: 37.8 m/s in, 28.6 m/s out, backwards). A character's restitution
  had no visible effect before a heavy body met it — check it. Since 2026-12-17 a character takes its contact from its
  mesh's material, not from its `Weight`: set it on the entity (`setContactProperties()`,
  [`20-physical-material-and-contact.md`](20-physical-material-and-contact.md)).

Measured (projet-alpha's `city`, a driverless car of 1888 kg driven by `setVehicleInput()` into a standing character
of restitution 0.1, window-less, validation layer loaded, 0 `VUID-`, 0 `[Error]`):

| Run-up | Car at the hit | Event | The car after |
|---|---|---|---|
| 12 m, half throttle | 10.3 m/s | one `Struck`: speed 10.34, mass 1888 | stopped dead (0.2 m/s, then 0), held while the character stood |
| 90 m, full throttle | 37.4 m/s | one `Struck`: speed 38.32, mass 1888 | 3.8 m/s back, then at rest |
| the character RUNS (3 m/s) into the parked car | 0 | none | — (the character slides round it) |

### Flying (2026-10-02)

The entity's free fly mode (`MovableTrait::enableFreeFlyMode()`, the flag a free-flying body already had) makes its
character FLY: the scene sets `CharacterController::setFlying()` from it before each step. In flight: no gravity, no
jump, no step-up, no ground probe; the WHOLE wanted velocity (up and down included) is reached with a response of
10 / s (about 0.1 s to start or stop); the capsule still depenetrates, collides and slides. Flying keeps the velocity
it had; back to walking, the flight's velocity splits into the horizontal velocity and a vertical speed (a fall). The
movement mode of Unreal's `CharacterMovementComponent` (`MOVE_Flying`). Measured on citadel (projet-alpha's Player,
10 m/s): W 9.97 m/s level, Space +10 m/s, Ctrl −10 m/s, stopped 0.1 s after the release, held against the barbican
tower with W down, landed 1 s after V off from 6 m. Before (P4 as first pushed), the controller ignored the flag: the
Player's former fly FORCE (500) became a wanted speed of 500 m/s horizontal, with gravity — "very fast, and it falls".

### Measured (`collision-debug`, ROW 6 and beside, 3 launches bit-identical)

| Station | Result |
|---|---|
| `BenchWalkFlat`, 1 m/s | 30 m in 30 s at y 0.010 (the skin), Y amplitude 0 |
| `BenchWalkRamp`, a 30° ramp | climbed to its top (y 3.10) and down the other side |
| `BenchWalkSteep`, a 50° ramp | blocked at its foot, grounded, still |
| `BenchWalkStairs`, S8's 0.29 m steps | climbed to the top (y 2.33) at 1 m/s, walked off its end |
| `BenchWalkPlatform`, on S9's platform | carried 4 m and back |
| `BenchWalkOnBox`, on a static 1 m box | stands, Y amplitude 0 |
| `BenchWalkPush` into a dynamic box | pushes it straight on at 1 m/s (2027-01-02, § Pushing a body; before, it hopped and was passed after 10 m) |
| `BenchStandSlope`, still on a 30° ramp | does not move (0 creep over 30 s) |

- citadel's west flight (34 steps of 0.29 m, the former `physics-step-up-pass` case): projet-alpha's Player walked up
  from y 0 to 9.65 m in 9 s at 1.4 m/s, grounded all the way (keyboard path, `keyDown(87)`).

### Traps met

- A character met TWICE by the physics step collided with its own capsule (0.91 m deep, normal +Y) and three
  depenetration passes put it 2.3 m under the one-sided ground: the physics octree held entities in several sectors
  (`OctreeSector::expand()`, fixed — `docs/subsystems/scenes/24-octree-storage-and-traversal-scenes-octreesector-hpp.md`).
  The step skips the character's own INDEX: it is sound only on a list free of duplicates (checked in Debug).

- A character standing still on a SLOPE crept downhill (1.3 cm/s on a terrain slope): the depenetration pushed it out
  along the slope's normal, the ground probe snapped it straight down — a little downhill every step. Out of a walkable
  surface the correction is now VERTICAL (the height that clears the same distance from the plane).

- A character starting a step closer than the skin to the ground met the ground at fraction 0 in every sweep — even
  along it — and never moved: the depenetration restores the skin (step 1).
- macOS: the component had every virtual inline, so the application held its own hidden typeinfo and the engine's
  `dynamic_pointer_cast` to it answered nullptr — no character on macOS. It has an out-of-line destructor (its key
  function); `docs/caution-points.md`. Since 2026-12-15 the cast is gone (`isComponent< T >()` on `classUID()`, RTTI off).
- A step's edge under the rounded bottom looked like a wall to the ground probe; the half-radius fallback probe, still
  behind the step, found the floor 0.2 m lower and snapped the walker back down: edges with a walkable top are support.
