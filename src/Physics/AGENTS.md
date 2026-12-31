# Physics System


Context for developing the Emeraude Engine physics system.


## Where the content is (router)

> ⚠️ This file is a ROUTER since 2026-09-27: its sections were moved VERBATIM to
> `docs/subsystems/physics/`, one file per topic (a very large section is a folder, one file per
> sub-topic). **Read only the file(s) matching the task** — never the whole folder. A reference
> elsewhere to "`src/Physics/AGENTS.md` § <Section>" means the row of that title below.

| Section | File | Size |
|---|---|---|
| Module Overview | [`docs/subsystems/physics/01-module-overview.md`](../../docs/subsystems/physics/01-module-overview.md) | 1 KB |
| Physics-Specific Rules | [`docs/subsystems/physics/02-physics-specific-rules.md`](../../docs/subsystems/physics/02-physics-specific-rules.md) | 4 KB |
| Development Commands | [`docs/subsystems/physics/03-development-commands.md`](../../docs/subsystems/physics/03-development-commands.md) | 1 KB |
| Important Files | [`docs/subsystems/physics/04-important-files.md`](../../docs/subsystems/physics/04-important-files.md) | 1 KB |
| Critical: Collision Normal Convention | [`docs/subsystems/physics/05-critical-collision-normal-convention.md`](../../docs/subsystems/physics/05-critical-collision-normal-convention.md) | 2 KB |
| Critical: Ground and Boundary Conventions (Y-UP, Aug 2026) | [`docs/subsystems/physics/06-critical-ground-and-boundary-conventions.md`](../../docs/subsystems/physics/06-critical-ground-and-boundary-conventions.md) | 3 KB |
| Critical: the box model's world AABB is the broad-phase envelope only | [`docs/subsystems/physics/07-critical-aabb-world-transform-with-orientedcuboid.md`](../../docs/subsystems/physics/07-critical-aabb-world-transform-with-orientedcuboid.md) | 1 KB |
| Development Patterns | [`docs/subsystems/physics/08-development-patterns.md`](../../docs/subsystems/physics/08-development-patterns.md) | 1 KB |
| Critical Points | [`docs/subsystems/physics/09-critical-points.md`](../../docs/subsystems/physics/09-critical-points.md) | 1 KB |
| GroundedSource System | [`docs/subsystems/physics/10-groundedsource-system.md`](../../docs/subsystems/physics/10-groundedsource-system.md) | 2 KB |
| CollisionModelInterface | [`docs/subsystems/physics/11-collisionmodelinterface.md`](../../docs/subsystems/physics/11-collisionmodelinterface.md) | 2 KB |
| Entity Physics Flags | [`docs/subsystems/physics/12-entity-physics-flags.md`](../../docs/subsystems/physics/12-entity-physics-flags.md) | 1 KB |
| Available Collision Primitives | [`docs/subsystems/physics/13-available-collision-primitives.md`](../../docs/subsystems/physics/13-available-collision-primitives.md) | 1 KB |
| Particle Physics & Modifiers | [`docs/subsystems/physics/14-particle-physics-modifiers.md`](../../docs/subsystems/physics/14-particle-physics-modifiers.md) | 1 KB |
| Detailed Documentation | [`docs/subsystems/physics/15-detailed-documentation.md`](../../docs/subsystems/physics/15-detailed-documentation.md) | 1 KB |
| Rigid-body rotation: who rotates, centre of mass, explicit / derived inertia, angular drag (P3) | [`docs/subsystems/physics/16-rigid-body-rotation.md`](../../docs/subsystems/physics/16-rigid-body-rotation.md) | 4 KB |
| Kinematic character controller: use, one step, measurements, traps (P4) | [`docs/subsystems/physics/17-kinematic-character.md`](../../docs/subsystems/physics/17-kinematic-character.md) | 6 KB |
| Static triangle meshes: use, where the step meets them, measurements (P5) | [`docs/subsystems/physics/18-triangle-mesh-statics.md`](../../docs/subsystems/physics/18-triangle-mesh-statics.md) | 4 KB |
| Wheeled vehicle: the model, one step, use, console, measurements, traps (bonus phase, decisions 15) | [`docs/subsystems/physics/19-wheeled-vehicle.md`](../../docs/subsystems/physics/19-wheeled-vehicle.md) | 8 KB |
| The physical material and the contact: who holds friction / restitution / rolling resistance / density, the resolution order, combine rules, JSON, traps (2026-12-17) | [`docs/subsystems/physics/20-physical-material-and-contact.md`](../../docs/subsystems/physics/20-physical-material-and-contact.md) | 5 KB |
| Internal edges: a body, a character, a sweep and a wheel meet the ground and a mesh triangle by triangle — the cone rule and the two-pass filter, the five sites, measurements, parity with other engines, traps (2026-12-18) | [`docs/subsystems/physics/21-internal-edges.md`](../../docs/subsystems/physics/21-internal-edges.md) | 19 KB |
| A round shape's separation followed by its core through the solver's sub-steps — the defect it fixed, the contract (`NarrowPhase::roundShape()`, `ContactSides`, `SoftStepSolver::Point` cores), measurements, parity, traps (2026-12-18) | [`docs/subsystems/physics/22-round-core-separation.md`](../../docs/subsystems/physics/22-round-core-separation.md) | 7 KB |
| The contacts of a body with ONE surface (the ground, a mesh) merged per direction — 5°, 4 points, the ids a body owns, the warm start by normal, a box meeting the face across an internal edge; what it changed (one rest depth, stacks, rolling), measurements, traps, parity (2026-12-19) | [`docs/subsystems/physics/23-manifold-merge.md`](../../docs/subsystems/physics/23-manifold-merge.md) | 9 KB |
| Joints: two bodies held together — a door, a chain, a trailer, a lift: `Node::join()`, `Physics/Joint/` (hinge, ball, slider, fixed; limits, spring, friction, motor, breaking), their place in the step (2026-12-30) | [`docs/subsystems/physics/24-joints.md`](../../docs/subsystems/physics/24-joints.md) | 6 KB |
| A blast: the bodies an explosion throws — `Physics::Blast`, `Scene::applyBlast()` (2026-12-31) | [`docs/subsystems/physics/25-blast.md`](../../docs/subsystems/physics/25-blast.md) | 2 KB |
| ⚠️ Physics overhaul (2026-10-01): analysis, owner decisions, phases P0-P5 and their items | [`docs/physics-overhaul.md`](../../docs/physics-overhaul.md) | 9 KB |
