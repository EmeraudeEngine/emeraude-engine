---
id: rolling-ball-rides-lower-with-its-spin
title: A rolling ball rides inside the ground, deeper as it spins faster — the solver turns a sphere's contact anchor with the body
status: in-progress
priority: high
scope: Physics/SoftStepSolver (solveContacts, prepare), Physics/NarrowPhase (the contact point of a round shape)
opened: 2026-12-18
tags: [physics, solver, contacts, sphere, rolling, defect]
---

# A rolling ball rides inside the ground, deeper as it spins faster — the solver turns a sphere's contact anchor with the body

## Why

Measured 2026-12-18 on the testbed's physics bench (`collision-debug`, `BenchGroundRoll`: a 0.5 m, 1 kg ball without
drag, launched rolling on the FLAT ground; Release, 60 Hz, Linux; run
[`../rundb/2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin.md`](../rundb/2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin.md)):

| Rolling at | Spin | Its centre rides under its height at rest by | Vertical velocity read at the end of a cycle |
|---|---|---|---|
| 5 m/s | 9.9 rad/s | 3.6 mm | −0.082 m/s |
| 10 m/s | 19.8 rad/s | 7 mm | −0.082 to −0.110 m/s |
| 20 m/s | 39.9 rad/s | 16 mm | −0.123 m/s |
| 40 m/s | 80.5 rad/s | 28 mm (5.7 % of its radius) | −0.122 to −0.150 m/s |

It is a steady state — no bounce, no loss of speed, the lane kept — and the ball comes back to its height at rest
(0.4997 m, velocity 0) as soon as it stops. It was there BEFORE the internal-edge work of 2026-12-18 (the same order
at the same spins, in the cycles where no ghost contact carried or kicked the ball): that work removed what hid it.

**Mechanism** (`Physics::SoftStepSolver::solveContacts()`): at each of its four sub-steps the solver recomputes a
point's separation from the motion of the step so far, the anchor ROTATED with its body
(`deltaPosition + deltaRotation.rotatedVector(anchor)`). That is right for a box: its corner is a material point.
It is wrong for a sphere: the anchor is the point under its centre, and the lowest point of a sphere does not move
when the sphere turns. Rotated with the spinning ball, the anchor rises by R (1 − cos(ω t)); a separation above zero
is solved as a speculative contact (the gap may close), so from that sub-step on gravity is no longer answered: the
ball settles at the depth where its contact reads as separated (the third sub-step's rise at 5 m/s, the second's at
10 m/s, the first's at 40 m/s — the computed table is in the run file), and ends every cycle falling.

What it costs today: a fast ball rides in the ground (2.8 cm at 40 m/s), and a rolling ball never reads a zero
vertical velocity (a measurement trap). Not measured: what it does to a rolling ball's friction, the contact being
solved in a part of the sub-steps only.

Unreal Engine 5 / Unity / Jolt / Box2D — their public sources, read 2026-12-18. None was run on this scene: what
follows is what their code computes, not a measurement.
- **Box2D** (the solver followed here; tags v3.1.0 and v3.2.0, `src/contact_solver.c`, `src/manifold.c`): the SAME
  formula. A circle's manifold point is halfway between the two surfaces (`b2CollideCircles()`), the anchors are
  fixed, and a sub-step's separation rotates them with the body (`ds = dp + rot(dqB, rB) - rot(dqA, rA)`, for every
  shape). Its note "fixed anchors for Jacobians for better behavior on rolling shapes (circles & capsules)" is about
  the lever arms: the separation still turns the anchor. The defect comes with the reference, it is not a porting
  mistake.
- **PhysX**, temporal Gauss-Seidel solver (`DyTGSContactPrep.cpp`, `solveDynamicContactsStep()`; Unity's built-in
  3D physics is an integration of PhysX, and which solver runs is a project setting): an iteration's separation is
  the prepared one, plus the accumulated LINEAR motion along the normal, plus the accumulated angular motion dotted
  with the prepared `ra x n` — the rotation to the FIRST order. A sphere's anchor is along the normal, `ra x n` is
  zero: its spin does not move its separation. PhysX's other solver (projected Gauss-Seidel) was not read.
- **Jolt** (`ContactConstraintManager.cpp`): a contact's velocity bias is set once, when the constraint is prepared
  (`CalculateNonPenetrationConstraintProperties()`: zero for a touching contact, the gap over the step for a
  speculative one), and is not followed between the velocity iterations; its position pass turns the body-local
  contact points and corrects beyond a 2 cm slop (`PhysicsSettings::mPenetrationSlop`).
- **Chaos** (UE5): not read — its source is under Epic's licence, and nothing found in its public API reference
  describes this level.

By what their code computes, a ball's spin does not enter its contact in PhysX's temporal solver nor in Jolt's
velocity solve: the engine is BELOW both here, at Box2D's level.

## What remains

Fixed on Linux, 2026-12-18 — the owner's decision ("the core of the model": the engine takes each round side's core
from its collision model, the solver follows the separation by that core, a box keeps exactly its anchor). The
mechanism, the contract, the parity and the traps are in
[`../subsystems/physics/22-round-core-separation.md`](../subsystems/physics/22-round-core-separation.md); the
measurements in run [`../rundb/2026-12-18-rtx-3070-ti-rolling-ball-round-core.md`](../rundb/2026-12-18-rtx-3070-ti-rolling-ball-round-core.md)
(the ball at its height at rest at the four speeds, the ridge ball still flying, 36 bench stations identical to the
bit, the city replay unchanged).

- [ ] Windows and macOS, on the committed tree: the physics bench and the city replay identical to Linux by cycle
  (the round stations included). Then this item is deleted (its knowledge is in doc 22).

## ⚠️ Traps

- The station that measures it must have NO angular drag: the bench's other balls (0.05) never spin faster than about
  12 rad/s, where the gap is 4 mm.
- A speculative contact that never closes is the symptom, not the cause: forbidding a touching contact to become
  speculative within a step would glue a body that really leaves (a box tipping off an edge, a ball over a ridge).
- Every rolling station moves with the fix: compare the physics (height, speed, lane, sleep cycle), not the bits.

## References

- Run [`../rundb/2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin.md`](../rundb/2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin.md).
- `Physics/SoftStepSolver.cpp`: `SoftStepSolver::solveContacts()` (the separation), `SoftStepSolver::prepare()` (the
  anchors — the contact's position minus each body's centre —, the adjusted separation); `Physics/NarrowPhase.cpp`
  (where a sphere's contact point is placed).
- [`../subsystems/physics/21-internal-edges.md`](../subsystems/physics/21-internal-edges.md) § Not proven (where it was
  found).
- E. Catto, Box2D (MIT, github.com/erincatto/box2d): `src/contact_solver.c`, `src/manifold.c`, tags v3.1.0 and
  v3.2.0. NVIDIA PhysX (Apache-2.0 by its file headers, github.com/NVIDIA-Omniverse/PhysX):
  `physx/source/lowleveldynamics/src/DyTGSContactPrep.cpp`. J. Rouwe, Jolt Physics (MIT,
  github.com/jrouwe/JoltPhysics): `Jolt/Physics/Constraints/ContactConstraintManager.cpp`,
  `Jolt/Physics/PhysicsSettings.h`. Unity manual, "Built-in 3D physics" (docs.unity.com). Ideas only, no code taken.
