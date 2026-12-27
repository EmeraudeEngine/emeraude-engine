---
id: physics-joints
title: Physics joints — ball, hinge, fixed, distance and slider constraints between two bodies
status: parked
priority: unranked
scope: src/Physics (SoftStepSolver), src/Scenes (Scene.physics.cpp, a component)
opened: 2026-12-27
tags: [physics, gameplay]
---

# Physics joints — ball, hinge, fixed, distance and slider constraints between two bodies

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

The solver links two bodies by a CONTACT only; its one other constraint is the vehicle's wheel (`SoftStepSolver::Wheel`).
Nothing holds two bodies together: no door on its hinges, no chain, rope or hanging lamp, no trailer, no ragdoll.

Unreal Engine 5 (Chaos: Physics Constraint, with limits, motors, springs and breaking) and Unity (Fixed, Hinge, Spring,
Character and Configurable Joint) both have them. The engine is BELOW them.

## What remains

1. **The constraints** in `SoftStepSolver`, solved every sub-step as the contacts and the wheels are (soft constraint, warm
   start, relax pass): ball, hinge, fixed, distance, slider. References: Box2D v3 (2D, the model of this solver) and Jolt
   (3D; both MIT).
2. **Limits** (a hinge's angles; a cone and a twist for a ball), then **motors and springs**, then **breaking** above a force.
3. **The scene side**: how a joint is created, who owns it, what happens when one of its two entities is removed. Following
   the doctrine: creating one returns an object whose destruction removes the joint.
4. **Bench stations** in the testbed's `collision-debug`: a pendulum (its period), a chain, a door against its limit, a heavy
   body hanging from a light chain, a hinge held by its motor.

To decide with the owner before the code: which joints the first lot holds (recommendation: ball, hinge and fixed, with their
limits: what the ragdoll and a door need), and whether two joined bodies collide with each other (usually not, by default).

## ⚠️ Traps

- **Islands**: the union-find links bodies by the step's contacts. A joint must link them too, or half a chain falls asleep
  while the other half moves.
- **Collision filter**: two joined bodies overlap at the joint; without an exclusion of the pair the contacts fight it.
- **Mass ratio**: a light link carrying a heavy body stretches under sequential impulses. Measure it, state the limit.
- **Determinism**: the joints are solved in an order fixed by the creation numbers, never by an address, and the angles go
  through the base's portable trigonometry. `PhysicsDigest` must stay identical between launches and between OS.
- A joint to a KINEMATIC body or to the static world (body 0) must work: a door hangs from a wall.
- The solver's `Body` is rebuilt for the step: a joint names its entities, never an index kept across two steps; its
  accumulated impulses are kept between steps for the warm start.

## References

- `src/Physics/SoftStepSolver.hpp` (§ Wheel: the example of a constraint added beside the contacts),
  `docs/subsystems/physics/02-physics-specific-rules.md` (step order, islands), `19-wheeled-vehicle.md`.
- E. Catto, "Solver2D" (2024) and Box2D v3's joints; Jolt Physics, `Physics/Constraints`.
- Unblocks: `ragdoll`.
