# Physics System Architecture

> [!IMPORTANT]
> **2026-10-01, physics overhaul P2**: the EXECUTION described below (phase 1: hard clip + velocity inversion against
> boundaries, ground and static entities; phase 2: Node ↔ Node through the old `ConstraintSolver`) is REPLACED by one
> pipeline — every contact (ground triangles, statics, nodes) is a manifold solved by `Physics::SoftStepSolver`, the
> boundaries keep their clip + bounce after it. Current pipeline: `docs/subsystems/physics/02-physics-specific-rules.md`;
> analysis, decisions and measurements: `docs/physics-overhaul.md`. The four entity KINDS below remain the authoring
> concepts; the gravity / grounded tables and the solver sections are history.

This document provides detailed architecture for the physics system, including entity types, collision semantics, and execution flow.

## Quick Reference: Key Terminology

- **Contact Manifold**: Data structure containing collision information (contact points, penetration depth, collision normal) between two entities.
- **Constraint Solver**: Iterative physics solver (Sequential Impulse method) that resolves collisions by computing and applying impulses to entities.
- **Hard Clipping**: Direct position correction that prevents entities from penetrating boundaries or ground, ensuring absolute constraint enforcement.
- **Velocity Inversion**: Manual velocity reversal applied for game design purposes (e.g., bouncing off invisible boundaries).
- **Impulse**: Instantaneous change in momentum applied to an entity (force × time), used to resolve collisions realistically.
- **Restitution** (the engine's former "bounciness"): surface property [0.0-1.0] that determines energy preservation in collisions (0 = no bounce, 1 = perfect bounce). With the friction (former "stickiness") and the rolling resistance it is the physical material's contact, never the body's: `docs/subsystems/physics/20-physical-material-and-contact.md`.
- **GroundResource**: Interface that provides ground height queries at any 2D coordinate: `(X, Z) → Y height`.

## Design Philosophy: Why 4 Entity Types?

The physics system distinguishes between **four fundamental entity types** to balance realism, performance, and game design needs:

1. **Boundaries** → Pure game design (invisible walls for player containment)
2. **Ground** → Hybrid approach (stability + realism)
3. **StaticEntity** → Performance optimization (immovable objects with simplified physics)
4. **Nodes** → Full realism (complete Newtonian physics simulation)

This separation allows each type to have **clear, non-overlapping collision semantics** while maintaining **uniform behavior within each type**.

## Entity Type 1: Scene Boundaries (World Cube Limits)

**Category:** Logical/Technical Constraint (Game Design)

**Purpose:** Define the playable area; nothing can exit this cube. Size is variable and fixed at scene loading time.

**Why It Exists:** Prevents entities from escaping the game world. Since invisible walls don't exist in reality, we fake physics for better game feel rather than attempting realistic simulation.

**Collision Behavior (2026-12-16, owner decision: the walls are solver contacts):**
- **Six half-spaces of the static world**: the solver meets them as it meets the ground (friction, stacking, sleep,
  impacts) — `Scene::resolveCollisions()` step 3b, `NarrowPhase::generateHalfSpace()`; a fast body meets them in the
  continuous collision like the ground (step 4b, `NarrowPhase::sweepHalfSpace()`).
- **Safety net**: a body found past a wall anyway is moved back onto it, its position only (step 7). A kinematic character is clamped by `Scene::insideBoundaries()`.
- ⚠️ HISTORY: until 2026-12-16 the boundaries were "NO manifolds, a hard clip + a manual velocity inversion after the
  solver". That bounce, at every step, with the body's own restitution and no friction, kept every pile against a wall
  awake forever (`docs/subsystems/physics/02-physics-specific-rules.md` step 3b).

## Entity Type 2: Ground (Scene Area Resource)

**Category:** Physical Surface (Hybrid Approach)

**Purpose:** Defines the terrain/floor height at any 2D coordinate `(X, Z)`. The `GroundResource` interface provides height queries: `getHeightAt(x, z) → y`.

**Why It Exists:** Ground is a physical surface that should behave realistically (bounce, friction), but we add hard clipping for guaranteed stability (prevents tunneling through terrain).

**Collision Behavior:**
- **Hard clipping:** Guarantees entities never penetrate below ground (stability).
- **+ Contact manifolds:** Creates manifolds for realistic physics resolution by the solver.
- **Restitution/friction:** Solver applies material properties (bounce, friction) based on surface and entity properties.
- **Realistic physics:** Behaves like any other physical surface after clipping.

**Implementation Guidelines:**
- **CRITICAL:** Calculate `penetrationDepth` BEFORE applying hard clip (otherwise penetration = 0 and solver won't work).
- Apply hard clip for stability: `if (entity.y > groundY) entity.setY(groundY);`.
- Create manifold with correct penetration depth for solver velocity correction.
- Check ground collision FIRST (before boundaries).

**Example:**
```cpp
float groundY = ground->getHeightAt(entity.x, entity.z);
float penetrationDepth = entity.y - groundY;  // Calculate BEFORE clip
if (penetrationDepth > 0.0F) {
    // 1. Hard clip for stability
    entity.setYPosition(groundY);

    // 2. Create manifold for solver (preserves penetration depth for velocity correction)
    ContactManifold manifold{entity, ground, penetrationDepth, normal};
    groundManifolds.push_back(manifold);
}
```

## Entity Type 3: StaticEntity (Kinematic Deflector)

**Category:** Physical Object with Kinematic Constraint (Performance Optimization)

**Purpose:** Static world objects that affect physics but never move themselves (e.g., buildings, rocks, walls).

**Why It Exists:** Performance and design simplification. In most games, static objects don't need full physics simulation (force accumulation, integration). StaticEntity has defined mass for correct collision response but is kinematically constrained (cannot move).

**Example Use Cases:**
- Normal game: House = StaticEntity (has mass ~50000 kg, never moves).
- Destructible game: House = Node (has mass, can be destroyed/moved).

**Collision Behavior:**
- **Contact manifolds:** Full manifold creation with defined mass (NOT infinite mass).
- **Impulse application:** Solver applies impulses ONLY to the moving Node, NOT to StaticEntity.
- **Mass matters:** StaticEntity mass affects collision response calculation (heavier StaticEntity = less bounce for the Node).
- **Simplified model:** No force accumulation or velocity integration for StaticEntity.

**Implementation Guidelines:**
- StaticEntity has `m_mass` defined (e.g., 50000 kg for a house, 10000 kg for a boulder).
- Flag check: `entity->isStatic()` returns true → solver skips impulse application to this entity.
- StaticEntity mass is used when calculating impulse magnitude on the colliding Node.
- StaticEntity position never changes during physics simulation.

## Entity Type 4: Nodes (Dynamic Entities)

**Category:** Full Physics Actors (Complete Realism)

**Purpose:** All dynamic game objects that move and interact through physics (players, projectiles, vehicles, movable objects).

**Why It Exists:** These are the primary simulation subjects. Nodes receive full Newtonian physics treatment with no compromises or simplifications.

**Collision Behavior:**
- **Contact manifolds:** Full manifold creation with both entities' masses considered.
- **Bilateral impulses:** Solver applies impulses to BOTH Nodes in a collision (Newton's third law).
- **Material properties:** Friction, restitution, drag, density all affect behavior.
- **Complete simulation:** Position integration, velocity integration, force accumulation, torque, angular velocity.

**Implementation Guidelines:**
- All Nodes participate equally in physics simulation (no special cases).
- Node↔Node collision: both receive impulses proportional to their masses.
- Integration: `position += velocity * dt; velocity += (forces / mass) * dt`.
- No exceptions or shortcuts; pure physics simulation.

## Physics Execution Order

The physics system executes in two phases per fixed timestep. See `Scene.physics.cpp:simulatePhysics()`.

Both phases walk the physics octree with `OctreeSector::forEachSector()`, which visits every
sector owning at least one element — inner nodes included, since an element lives in the deepest
sector that fully contains it and anything straddling a boundary therefore sits on an inner node —
and hands the callback the inherited candidates (ancestors) plus the sector's own elements.
**Pairing contract:** at each sector, `owned × owned` and `owned × inherited`, nothing else; every
pair whose bounds can overlap is produced exactly once, so there is no deduplication anywhere.
See `src/Scenes/AGENTS.md` § "Octree storage and traversal" for the proof and the measurement that
motivated it (a leaf-only walk with a pair hash set: 23 ms per tick on 121 nodes, 2026-09-03).

### Phase 1: Static Collisions (Per-Entity Accumulation)

For each movable entity, once, at the sector that OWNS it:

```
1. Accumulate corrections from all static sources:
   a. Boundary corrections (if the owning sector touches the world border)
   b. Ground corrections (track separately for grounded state)
   c. StaticEntity corrections (track dominant collision entity):
      → the statics inherited from the ancestor sectors
      → the statics of the sector's subtree that intersect the movable's AABB
        (OctreeSector::forTouchedSector) — a body straddling two child sectors
        must meet the small statics of BOTH
      → STEP UP (2026-09-28): a GROUNDED body with a step height
        (MovableTrait::setStepHeight(), 0 = off, the default) pushed back
        SIDEWAYS by a static whose top stands at most that high above its feet
        is lifted onto it instead (correction straight up, normal pointing
        down into the step: the horizontal velocity is kept, the body grounds
        on it). Without it an AABB body stops dead against any step — the
        solver resolves along the smallest penetration, the horizontal one.
        ⚠️ HISTORY: removed with the P2 pipeline and the P4 kinematic character
        (2026-10-02): stairs are climbed by the character controller's
        step-up (docs/subsystems/physics/17-kinematic-character.md).

2. Track dominant collision source:
   → Which source had deepest penetration?
   → Store GroundedSource + entity pointer for grounded state

3. Apply combined position correction:
   → Single moveFromPhysics() call with total correction

4. Apply collision response:
   → Velocity bounce based on dominant normal
   → Set grounded state with appropriate source
   → Priority: Ground > Boundary > Entity
```

### Phase 2: Dynamic Collisions (Node ↔ Node)

```
1. Iterate every octree sector owning elements (forEachSector)
   → Pair each owned movable with the owned elements after it and with the inherited ones
   → Skip non-movable entities
   → Skip pairs where BOTH entities are simulation-paused (sleep optimization)
   → Active-vs-paused pairs ARE tested (paused nodes are still solid)

2. Detect collisions:
   → detectCollisionMovableToMovable() creates ContactManifolds
   → Track involved entities for boundary re-clipping

3. Resolve via Sequential Impulse Solver:
   → ConstraintSolver::solve(manifolds, dt)
   → 8 velocity iterations, 3 position iterations
   → Impulses applied to both bodies (mass-proportional)
   → Grounded state set with GroundedSource::Entity

4. Re-clip involved entities:
   → Impulse resolution may push entities outside boundaries
   → clipInsideBoundaries() for all involved entities
   ⚠️ HISTORY: clipInsideBoundaries() lost its last caller with P2 and was removed
   (2026-12-16); the walls are solver contacts (step 3b of the current step).
```

### Node Sleep/Wake System

⚠️ HISTORY: the per-node sleep (`checkSimulationInertia()`: 30 stable frames ON the ground or the world floor) was
replaced by the physics step's ISLANDS (P5, 2026-10-02): `docs/subsystems/physics/02-physics-specific-rules.md` steps 1c,
2 and 8.

- **Paused ≠ non-collidable.** A sleeping body is still a solid body in the physics octree (infinite mass for the solver).
- An island (the dynamic bodies linked by contacts) sleeps when ALL its bodies have been slow for 0.5 s, on any support.
- It wakes as a whole: a contact with an active or a moving kinematic body, an impulse or a force (`addForce()` →
  `pauseSimulation(false)`), a move of one of its bodies.

### Collision Normal Convention

⚠️ HISTORY: the models' `isCollidingWith()` (an MTV pushing A out of B) and the `ConstraintSolver` that negated it
were removed by the physics overhaul (P2, 2026-10-01; P3.a, 2026-10-02). The contacts now come from
`Physics::NarrowPhase` as base contact manifolds whose normal points FROM A TO B, the convention of
`Physics::SoftStepSolver` — no negation anywhere (`subsystems/physics/05-critical-collision-normal-convention.md`).

See: `Physics/AGENTS.md` → "Critical: Collision Normal Convention" for bug pattern details.

### Key Implementation Details

- **No pair deduplication:** the per-sector pairing rule of `forEachSector()` produces each pair
  once by construction. The former `createEntityPairKey()` + `unordered_set` re-hashed every
  inherited pair once per leaf and saturated the logic thread — do not reintroduce a dedup set.
- **Grounded marking:** Only mark grounded if collision normal is ~vertical (Y > 0.7 threshold)
- **Static-only grounding:** ConstraintSolver only grounds against non-movable bodies
- **Boundary re-clip:** Critical to prevent impulse resolution pushing entities out of world
- **The same bits on every OS (opt-in, 2026-12-17):** built with emeraude-base's `EMERAUDE_PORTABLE_FLOATING_POINT`
  (correctly rounded float trigonometry; Off by default, On in the downstream testbed) and its `-ffp-contract=off`
  (no FMA contraction: part of the option until 2026-12-19, unconditional on GCC / Clang since, base
  `docs/integration.md`), the physics
  bench is bit-identical on Linux x86-64, macOS arm64 and Windows MSVC, every station and every cycle. What keeps it so:
  every float `sin` / `cos` / `tan` / `atan2` of the step goes through `Math::sine()`, `cosine()`, `tangent()`,
  `arcTangent2()` (the solver's slip angles, the vehicle's steering, `rotatedAbout()`, the slope and walkable
  cosines, and the base's rotation builders the integration calls), never `std::sin` and the like. `acos`, `asin`,
  `exp`, `pow` have no port: the step's `pow` / `exp` (`Physics.hpp`: the angular drag factor, whose exponent is exactly
  1 at the physics rate, and the atmosphere's density) did not make the bench part; a new transcendental call in the
  step is a cross-OS risk to measure with the bench on the three machines before it lands. Without the option the promise is the same
  machine and binary only (`physics-bench.py --compare` by cycle). `docs/physics-overhaul.md` decision 3, emeraude-base
  source-tree doc 32.
  The cross-OS instrument is the replay file (`docs/subsystems/scenes/28-physics-digest-and-replay.md`): one drive
  recorded on Linux replays to the same per-cycle digests of EVERY body on Windows and macOS (2026-12-18, run
  `2026-12-18-multi-city-replay-three-os`: 983 cycles of the reference, 1847 between Windows and macOS).
  History, what the option removed (2026-11-22, the defect that started it): one car dropped on one ground came to
  rest 15.8 mm lower on macOS arm64 — (27.7815, 0.1384, −8.0260) — than on Linux and Windows x86-64 —
  (27.7749, 0.1542, −8.0292) — asleep and stable on each, and Windows equalled Linux to four decimals only. Without
  FMA contraction the bench went from 42 differing stations to 13 on arm64 (and the straight-line car became
  bit-identical); the float trigonometry of glibc, Apple's libm and the UCRT, which round differently on millions of
  floats, was the rest (runs `2026-12-17-apple-m6-fp-contract-off-bench`,
  `2026-12-17-multi-libm-float-trig-cross-os-drift`). ⚠️ Compare poses of ONE engine version only, read once the body
  sleeps, counted in CYCLES (a demoted macOS process ran at a fifth of its logic rate: `docs/caution-points.md`
  § *macOS: App Nap demoted a window-less process after 30 s*).

## Design Principles Summary

| Entity Type     | Physics Approach        | Collision Method              | Purpose                          |
|-----------------|-------------------------|-------------------------------|----------------------------------|
| **Boundaries**  | Fake physics            | Hard clip + velocity inversion | Game design constraint          |
| **Ground**      | Hybrid                  | Hard clip + manifolds         | Stability + realism             |
| **StaticEntity**| Simplified realistic    | Manifolds (no impulse recv)   | Performance optimization        |
| **Nodes**       | Full realistic          | Manifolds (bilateral impulse) | Pure Newtonian simulation       |

**Core Principles:**
- **Separation:** Each type has clear, non-overlapping collision semantics.
- **Consistency:** Within each type, behavior is uniform and predictable.
- **No leakage:** Implementation details of one type don't affect others.
- **Explicit tradeoffs:** Each type represents an explicit design decision (realism vs performance vs game feel).

## GroundedSource System

The physics system tracks not just WHETHER an entity is grounded, but WHAT TYPE of surface it's grounded on. This enables differentiated behavior for gravity and friction.

### GroundedSource Enum

```cpp
enum class GroundedSource : uint8_t {
    None,      // Not grounded
    Ground,    // On terrain (GroundResource)
    Boundary,  // On world boundary
    Entity     // On StaticEntity or Node
};
```

### Differentiated Gravity Behavior

| Grounded On | Gravity Applied? | Rationale |
|-------------|------------------|-----------|
| Ground | No | Terrain is stable, infinite mass |
| Boundary | No | World limits are absolute constraints |
| Entity | **Yes** | Can walk off platforms, entities can move |
| None | Yes | Freefall |

**Key Design Decision:** When grounded on an Entity (StaticEntity or Node), gravity continues to apply. This prevents the "floating platform" bug where entities would remain suspended in air after walking off a platform edge due to the grounded grace period.

### Implementation

```cpp
// MovableTrait.cpp:updateSimulation()
const bool isOnStableSurface = this->isGroundedOnTerrain() || this->isGroundedOnBoundary();

// Gravity only blocked for stable surfaces
const bool shouldApplyGravity = !isOnStableSurface && !this->isFreeFlyModeEnabled() && !objectProperties.isMassNull();
```

### Grace Period

Grounded state persists for 15 frames (`GroundedGracePeriod`) after losing contact to prevent jitter. The grace period only decrements when Y velocity is significant (> 0.001 m/s).

See: `MovableTrait.hpp`, `MovableTrait.cpp:updateGroundedState()`

## Physics Modifiers (Force Zones)

Modifiers are components that apply forces to entities within a defined influence area. Unlike collisions, modifiers don't prevent movement but push/pull entities.

### Available Modifiers

| Modifier | Effect | Use Cases |
|----------|--------|-----------|
| `SphericalPushModifier` | Radial force outward from center | Explosions, repulsors |
| `DirectionalPushModifier` | Constant force in one direction | Wind, conveyor belts |

### Influence Area System

Modifiers use an influence area to define their zone of effect and force falloff:

**SphericalInfluenceArea** (`SphericalInfluenceArea.cpp/.hpp`):
- Defines sphere with inner and outer radius
- Inside inner radius: full influence (1.0)
- Between inner and outer: linear falloff
- Outside outer radius: no influence (0.0)
- Supports both Sphere and AABB collision models

**CubicInfluenceArea** (`CubicInfluenceArea.cpp/.hpp`):
- Defines oriented box in modifier's local space
- Uses parent entity's world matrix for transformation
- Returns full influence (1.0) for entities inside, 0.0 outside
- Supports both Sphere and AABB collision models

### Modifier Execution Flow

```
Scene::applyModifiers() [Scene.physics.cpp]
├── For each Node with physics:
│   ├── Get entity's AABB in world coordinates
│   ├── For each modifier in m_modifiers:
│   │   ├── Call modifier->getForceAppliedToEntity(worldCoords, aabb)
│   │   │   ├── Check influenceArea()->influenceStrength()
│   │   │   └── Return force vector scaled by influence
│   │   └── Accumulate force
│   └── Apply total force to entity
```

### CRITICAL: World Coordinates Convention

**The `worldBoundingBox` parameter passed to influence area methods is ALREADY in world coordinates.**

When `CollisionModel::getAABB(worldFrame)` is called, it returns an AABB with min/max positions that are absolute world positions, NOT relative offsets.

**Correct usage:**
```cpp
// worldBoundingBox.minimum() and maximum() are WORLD positions
const auto & boxMin = worldBoundingBox.minimum();
const auto & boxMax = worldBoundingBox.maximum();
// Use directly for intersection tests
```

**WRONG (historical bug):**
```cpp
// DO NOT add entity position - it's already included!
const auto worldMin = targetPosition + worldBoundingBox.minimum(); // WRONG!
```

### Sphere-AABB Intersection (SphericalInfluenceArea)

Algorithm: Find closest point on AABB to sphere center, check distance.

```cpp
// Find closest point on box to sphere center
Vector<3> closestPoint(
    std::clamp(sphereCenter[X], boxMin[X], boxMax[X]),
    std::clamp(sphereCenter[Y], boxMin[Y], boxMax[Y]),
    std::clamp(sphereCenter[Z], boxMin[Z], boxMax[Z])
);
float distance = (closestPoint - sphereCenter).length();
bool intersects = distance <= sphereRadius;
```

### AABB-vs-Oriented-Box Intersection (CubicInfluenceArea)

Algorithm: Transform AABB center to modifier local space, expand bounds by half-extents.

```cpp
// Transform world AABB center to modifier's local space
const auto center = (boxMin + boxMax) * 0.5F;
const auto localPos = getPositionInModifierSpace(center); // Uses inverted model matrix

// Test with expanded bounds (accounting for AABB size)
bool intersectsX = localPos[X] + halfExtentX >= -m_xSize && localPos[X] - halfExtentX <= m_xSize;
// ... similar for Y, Z
```

### Performance Note

Currently, modifiers are stored in one ordered map (`m_modifiers`, keyed by `ModifierKey`: the entity's
`creationNumber()`, then the modifier's `linkOrdinal()`; a stable order since 2026-12-20, as the forces are summed in it)
and iterated for every entity each frame. This is O(entities × modifiers).

**Future optimization:** Integrate modifiers into the physics octree for O(log n) spatial queries, similar to entity collision detection.