---
id: rolling-ball-rides-lower-with-its-spin
title: A rolling ball rides inside the ground, deeper as it spins faster — the solver turns a sphere's contact anchor with the body
status: open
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

Unreal Engine 5 / Unity: NOT compared. No other engine was run on this scene, and how Chaos, PhysX and Jolt follow a
round body's contact between solver iterations was not read — the first thing to do. A ball that sinks with its speed
would be below any of them; the claim waits for the reading.

## What remains

- [ ] Read the references first (ideas, never code; cite them): Box2D v3 `contact_solver.c` — the solver followed
  here — for how it anchors a circle's manifold point; Jolt's contact constraint (the local contact points of a
  sphere); PhysX and Chaos for a rolling sphere on a mesh.
- [ ] Owner decision — WHICH fix. Candidates to weigh once the references are read:
  - the anchor of a ROUND shape is its core point (a sphere's centre, the point of a capsule's inner segment) plus a
    radius along the contact normal: the core turns with the body, the radius part does not. Exact for a sphere and
    for a capsule rolling about its axis; one more vector per point, or a flag and the radius;
  - recompute the true separation from the shapes at every sub-step: exact for every shape, four narrow phases per
    step;
  - anything else the references show.
- [ ] Decide what a capsule and a point model get (a point model is a sphere world shape).
- [ ] Proof: `BenchGroundRoll` at 5, 10, 20 and 40 m/s (the height at rest's, the end-of-cycle vertical velocity 0,
  the speed and the lane kept), `BenchRidgeBall` over its ridge (a real separation must still separate), the balls on
  a slope and on a mesh, the box stations identical BY CYCLE (a box's anchors must keep turning), the `city` replay
  digests re-recorded on the three OS.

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
