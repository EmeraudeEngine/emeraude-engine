## The physical material and the contact (2026-12-17)

> Owner decision 2026-12-17 ("on rétablit les propriétés de surface au premier plan et on refactorise ça correctement"):
> what a SURFACE gives a contact lives in the physical material, never in the body. Item
> `physical-material-carries-the-contact` closed 2026-12-17 (engine 3f762c77, validated on Linux, macOS and Windows:
> runs `2026-12-17-apple-m6-physical-material-rolling-validation`, `2026-12-17-rtx-3500-ada-physical-material-rolling-validation`).

### Who holds what

| Property | Holder | Why |
|---|---|---|
| mass, inertia tensor, centre of mass | `Physics::BodyPhysicalProperties` (on each component, aggregated by the entity) | the body's |
| frontal area (`FrontalArea`, was `Surface`), drag, angular drag | `BodyPhysicalProperties` | how the AIR drags the body |
| density | `Physics::PhysicalMaterial` (every graphics material: `Material::Interface::physicalMaterial()`) | the matter's: the mass of a generated cuboid or sphere follows it (§ The mass that follows the matter) |
| friction, restitution, rolling resistance | `Physics::ContactProperties`, declared OPTIONALLY by a `PhysicalMaterial`, or overridden by the entity | the surface's |
| tyre grip (2026-12-17) | `ContactProperties::tyreGrip`, same holders | the surface's, for a vehicle's TYRE only (§ The tyre grip) |

The state of the art separates them the same way: Box2D v3 `b2SurfaceMaterial` (friction, restitution, rolling
resistance), PhysX `PxMaterial`, Jolt `PhysicsMaterial`, Bullet's per-object friction / rolling friction.

### Where a contact's values come from

- **A body or a static entity**: `AbstractEntity::contactProperties()`, resolved in this order:
  1. the entity's override, `setContactProperties()` (cleared by `clearContactProperties()`);
  2. the contact the physical material of its FIRST component that shapes the collider
     (`contributesToEntityExtents()`) and draws something declares — the material of its renderable's first layer;
  3. `Physics::DefaultBodyContact`: friction 0.5, restitution 0.5, rolling resistance 0 (the former defaults).
- **The ground**: `Scene::groundContactProperties()`, the contact the ground renderable's first-layer material declares
  once the ground is PUBLISHED (its load over, `isReadyForInstantiation()`), else `Physics::DefaultStaticWorldContact` (friction 1.0, restitution 0: the body's own feel dominates —
  the former `GroundFriction` / `GroundRestitution` constants). Read once per physics step. One surface for the whole
  ground: per triangle / per terrain zone is not supported.
- **The world box's six walls**: `Scene::boundaryContactProperties()`, set by `setBoundaryContactProperties()`,
  default `DefaultStaticWorldContact`.
- **The pair**: `ContactProperties::combine()` — friction = the geometric mean (P2), restitution = the larger (P2),
  rolling resistance = the larger (2026-12-17: a rubber ball keeps its resistance on a floor that declares none).
  The same rule for body × body, body × static, body × ground, body × wall, and the continuous collision's
  restitution. The tyre grip is never combined (a wheel reads the surface it touches; `combine()` returns 1).

### Declaring it

- In a material file: an optional `"PhysicalMaterial"` object — `"Density"` (kg/m³, > 0), `"Friction"` (≥ 0),
  `"Restitution"` ([0, 1]), `"RollingResistance"` (≥ 0), `"TyreGrip"` (≥ 0). The contact is declared when one of its four keys is present
  (the others take `DefaultBodyContact`'s values). A refused object is reported (`[Error]`) and leaves the defaults:
  the material still draws. Read by `StandardResource::load()`.
- In code: `material.physicalMaterial().setContact({.friction = …, .restitution = …})` on a material the caller OWNS
  (an actor's own material: `Actor::Ball`, `Battery`, `HealthPack`), `entity->setContactProperties({…})` otherwise.
- TileWorld: `SurfaceSlot::contact` (optional) is applied as each built entity's override; without it the slot's
  material speaks (owner, 2026-12-17: kept — a per-world feel without touching the shared store materials).

### The mass that follows the matter (2026-12-23, owner decisions)

`BodyPhysicalProperties` holds its mass one of two ways:

- **authored**: `setMass()`, `setProperties()` with a mass. Nothing computes it again;
- **from the matter**: `setMassFromVolume(volume, density)` keeps the solid volume (`solidVolume()`), and
  `updateMassFromDensity()` computes volume × density again. `AbstractEntity::updateEntityProperties()` calls it for each component
  whose renderable is published, with the density of its first layer's material (the material its contact is read from).

`Toolkit::generateCuboidInstance()` and `generateSphereInstance()` use the second one: a store material may still be loading on a
pool worker. The density is the material's when it `isLoaded()`, else `PhysicalMaterial::DefaultDensity` until the load ends.

- **An authored mass always wins**, even set to the value the body already has: the volume is forgotten.
- **Without a material** the default one is drawn, and its density applies (1000 kg/m³). Until 2026-12-23 it was 1 kg/m³: a 1 m cube
  weighed 1 kg.
- ⚠️ **Until the load ends the mass is provisional**: a collision during that time uses it (owner decision, rather than a frozen
  body or a scene build that waits). A body that must have its mass from its first cycle declares it.
- ⚠️ A `setDensity()` on a material whose entities exist reaches them at their next component update only, like the contact.
- Unreal Engine 5 computes the mass from the body's shape and the density of its physical material (its Physical Materials
  reference); Unity's `Rigidbody.SetDensity()` computes it from the colliders when it is called (its Scripting API).

Proof: `docs/rundb/2026-12-23-rtx-3070-ti-mass-follows-the-material-density.md`; the same masses on macOS and Windows
(`…-apple-m6-…-validation.md`, `…-rtx-3500-ada-…-validation.md`, the same day).

### ⚠️ Traps

- ⚠️ **A graphics material is a SHARED resource**: the toolkit's coloured materials, every store material
  (`Walls/StoneWall001`…) are one instance per process, reused by every demo. A contact declared on one changes every
  body drawn with it, in every scene loaded afterwards. A per-body or per-demo feel is the ENTITY's override — which is
  why the testbed's demos (Liminal, Citadel, Labyrinth, City, the bench) use `setContactProperties()`.
- ⚠️ **The material's contact is read when the components update** (`updateEntityProperties()`, which a component
  finishing its load triggers): declare it before the entity is built. A `setContact()` on a material whose entities
  exist reaches them only at their next component update.
- **An entity linked while its mesh is loading** has `DefaultBodyContact` until that load ends, then the material's contact
  at the next logic cycle (2026-12-23; before, it read the layers while the loader wrote them: scenes doc 12, rule 5).
  Measured: 50 `Actor::Ball` of the testbed's `game-logic`, linked before their mesh is loaded, dropped from 10 m: they
  leave the ground at 0.8499 of their arrival speed (declared 0.85; the default body gives 0.5).
  ⚠️ One to three of the 50 rebound a cycle later or differ at the seventh digit, never the same ones from one launch to the
  next: the demo draws their places at random and these fall against a building, which pushes them out (5 of 5 in two
  recordings). Compare the most common rebound, never the extremes.
- ⚠️ **The FIRST shaping component's material decides**, not an average: an actor whose collider is shaped by its mesh
  (a store mesh) and whose mass is a `Weight` component takes the MESH material's contact, never the weight's — the
  walkers (`Revenant`, `Paladin`, `Fox`), the player and the drone override it on the entity. Until 2026-12-17 the
  contact was the average of the massive components' bounciness / stickiness.
- ⚠️ **The mesh JSON's `Mass`, `Surface`, `Bounciness`, `Stickiness` keys were never read**:
  `BodyPhysicalProperties::setProperties(const Json::Value &)` has no caller (found 2026-12-17; item
  `mesh-json-physical-keys-are-never-read`).
- A particle never collides: `ParticlesEmitter::setParticlePhysicalProperties()` takes no contact.
- The console: `Weight`'s and `ParticlesEmitter`'s states report `frontalArea` (was `surface`); `bounciness` and
  `stickiness` are gone from them.

### Proof

`physics-bench` (collision-debug, 52 stations, 1800 cycles) identical TO THE CYCLE before and after the refactor
(the run file in `docs/rundb/`).

## The tyre grip (2026-12-17, owner decisions; item `tyre-friction-ignores-the-road-surface`)

- **What**: `ContactProperties::tyreGrip` (default 1, finite, ≥ 0) is the grip a vehicle's tyre finds on the surface,
  relative to the dry asphalt its friction curves describe: the wheel's curves (their values AND their peaks, the
  friction ellipse's axes) are multiplied by it. 1 = the curves as they are; ice ≈ 0.1. Declared like the rest of the
  contact (the entity's override, the material's `"TyreGrip"`, a TileWorld `SurfaceSlot::contact`); the ground's comes
  from `groundContactProperties()`.
- **Why a separate field** (owner: "Separate tyre grip"): the Coulomb `friction` is tuned for bodies sliding on each
  other (projet-alpha's city: asphalt 0.8, grass 0.6, chosen for boxes); a tyre on a surface is another pairing. Scaling
  the curves by `friction` would have cut the city car's grip by 20 %; Jolt's default (the geometric mean
  `sqrt(μ_tyre × μ_body)`, `VehicleConstraint::mCombineFriction`, MIT, body default 0.2) changes every car and leaves a
  tyre 22 % of its grip on ice (0.05). PhysX gives its tyres a friction per material too (cited from memory).
- **Where** (engine): the wheel cast keeps the surface of its earliest hit (`Scene::resolveCollisions()` § 1d: the
  ground's or the hit entity's `contactProperties().tyreGrip`) in `SoftStepSolver::Wheel::surfaceGrip`; the solver
  multiplies the curves' coefficients and peaks by it (`prepareWheels()` and every sub-step); the vehicle keeps it in
  `WheelState::surfaceGrip` (1 off the ground), and the traction control and the ABS cap at μ_peak × that grip × the
  load × the radius (the last step's grip, as the load: owner, "the aids follow the surface"). Each wheel reads its own
  surface: a split-μ road brakes each side at its grip.
- The console: `getNodePhysics()`'s `vehicle.wheels[].surfaceGrip`.
- **Proof** (2026-12-17, run `docs/rundb/2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab.md`): the 52 older bench
  stations identical to the bit over 5400 cycles (× 1 is exact: a surface that declares no grip changes nothing); the
  new `BenchCarLowGrip` (BenchCarStraight's twin on a 0.3-grip slab) accelerates at 0.314 of the straight car and brakes
  at 0.298 g — the curve's sliding μ 1.0 × 0.3; the straight car's own braking (0.69 g) is limited by its brake torque,
  not by its grip, so the braking ratio is 0.43, not 0.3.
- **Peers** (engine `08e8223a`, projet-alpha `df604ec2`; runs `2026-12-17-apple-m6-tyre-grip-validation`,
  `2026-12-17-rtx-3500-ada-tyre-grip-validation`): macOS (AppleClang, arm64) and Windows (MSVC `/W4 /WX`, Release and
  Debug) build without a warning; `BenchCarLowGrip` gives Linux's numbers on both (5.508 m/s at cycle 300, 5.17 m of
  braking); on each OS the 52 older stations are identical to the bit to a build of the heads before the lot, so the
  × 1 stays exact where AppleClang contracts multiply-adds too.
- A downstream use: projet-alpha's `city` gives its grass slot 0.45 and keeps 1 elsewhere (owner, 2026-12-17); its
  car on the lawn starts at 0.58 and stops at 0.55 of what it does on the road beside it (the run is in projet-alpha's
  rundb).
- ⚠️ **One grip for the whole ground**, like the rest of its contact: a terrain's grass and its road grip alike until
  the ground carries per-zone surfaces.

## The rolling resistance (2026-12-17, owner decision; engine 3f762c77)

Box2D v3's rolling resistance (Erin Catto, MIT: `contact.c` `b2UpdateContact()`, `contact_solver.c`), in 3D:

- **Where**: `SoftStepSolver`, per MANIFOLD, after its points (normal, then friction), in both passes (soft solve and
  relax), warm-started from the contact cache (`CachedManifold::rollingImpulse1/2`).
- **What**: the relative angular velocity of the two bodies IN THE TANGENT PLANE (the manifold's two tangents) is driven
  to 0 by an angular impulse, clamped to a disc of radius `rollingResistance × rolling radius × Σ normal impulses` of
  the manifold (a torque μr · r · N over the sub-step). A spin about the contact NORMAL is not resisted (Box2D is 2D:
  it has no such axis; a torsional friction is a separate question, not built).
- **The rolling radius** (`SoftStepSolver::Body::rollingRadius`): a sphere's or a capsule's radius at world scale
  (`NarrowPhase::coreRadius()`), 0 for every other shape and for the static world; the manifold uses the LARGER of
  its two bodies' (Box2D's rule). The coefficient is the pair's `combine()` (the larger).
- **Cost**: none where nothing declares it — `rollingLever > 0` gates the solve and the warm start; every station
  without it stayed identical to the cycle.

### What it does (measured, `collision-debug` row 10, `BenchGrooveBall*`, rolling resistance 0.05)

| Ball (slope) | angular drag 0.5, no rolling resistance | rolling resistance 0.05, angular drag 0.01 |
|---|---|---|
| A (60°) | creeps down the groove at 0.0215 m/s, never sleeps | rolls down at ≈ 0.77 m/s, leaves the slope, asleep on the ground at cycle 1258 |
| B (75°) | creeps at 0.0055 m/s, never sleeps | held in the groove, asleep from the first cycle |
| C (85°) | slides off, asleep on the ground | slides off, asleep on the ground |

Runs: `2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls`, `…-torsion-probe-groove-balls`,
`…-groove-ball-angular-drag-probe`, `…-groove-balls-rolling-resistance-and-light-angular-drag`.

### ⚠️ Traps

- ⚠️ **A rolling resistance does not stop a ball on a slope steeper than about atan(μr)** (0.05 → 2.9°): a ball in a
  20° groove rolls down, as a real one does. B is held only because its narrow wedge multiplies the normal loads.
- ⚠️ **An angular drag of 0.5 hides everything**: it is per cycle (doc 16 § Angular drag, 41.6 /s), so a ball reaches
  a terminal crawl on any slope and never sleeps. With the rolling resistance, `Actor::Ball` went to 0.01
  (owner, 2026-12-17).
- A torsion probe (the normal axis clamped like the roll, removed) also stopped ball A, but only through a 2.5 cm
  lever: a real contact's torsion is μ · N times a patch radius of about a millimetre for a hard ball.
