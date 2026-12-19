# A round shape's separation is followed by its core (2026-12-18)

> Owner decision, 2026-12-18 ("the core of the model"): the engine takes each ROUND side's core from its collision
> model, and the contact solver follows a point's separation through the sub-steps by that core; emeraude-base, its
> contact generators and the internal-edge rule do not change; a box keeps exactly its anchor. Fixes item
> `rolling-ball-rides-lower-with-its-spin` (closed 2026-12-18: the same bits on the three OS).

## The defect it fixes

`SoftStepSolver::solveContacts()` recomputes a point's separation at every sub-step from the motion of the step so far
(Box2D v3's soft step): `separation = adjusted + n · ((dpB + rot(dqB, rB)) − (dpA + rot(dqA, rA)))`. With `r` the
CONTACT anchor (the contact point minus the body's position) this is right for a box — its corner is a material point —
and wrong for a ball: its lowest point does not move when it spins, but the anchor turned with the spinning ball rises
by R (1 − cos ωt), the contact reads as separated (speculative) in the last sub-steps, gravity is no longer answered,
and a rolling ball rode under its height at rest: 3.6 mm at 5 m/s, 7.1 mm at 10, 16.1 mm at 20, 28.4 mm at 40 m/s
(a 0.5 m ball), ending every cycle with −0.08 to −0.15 m/s of vertical velocity
(run `../../rundb/2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin.md`).

## The contract

- `Physics::NarrowPhase::roundShape(model, frame)` gives a ROUND model in the world as a capsule (its core segment and
  its radius), from the same world shape as the contacts (`toWorldShape()`, without the speculative margin: the margin
  moves no core): a capsule as it is, a sphere as a capsule of zero length at its centre, a point model as one of zero
  length and radius; nothing for a box or a triangle mesh (answered before any world shape is built).
- `Scenes/Scene.physics.cpp`: `appendManifold(contact, sides, keySub, surface, manifolds)` takes a `ContactSides` —
  the two body indices, the two warm-start keys, each side's round shape — and sets, for every point, `coreA` /
  `coreB`: the round side's core point under the contact (`Capsule::closestPointOnAxis(point)`: a sphere's centre, the
  closest point of a capsule's segment), the contact point itself for a side that is not round. The four sites: the
  ground (`GroundContactCollector`, the body is A), a mesh (the body's side, A or B — the manifold is flipped when the
  mesh is A, the core follows the side), a pair of shapes (both sides), the world box's walls (the body is A).
- `Physics::SoftStepSolver::Point`: `coreA` / `coreB` (world, set by the narrow phase), `coreAnchorA` / `coreAnchorB`
  (minus each body's position, set by `prepare()`). `prepare()` computes the adjusted separation with the core anchors,
  `solveContacts()` turns the CORE anchors with the bodies to follow the separation. The lever arms of every impulse
  (normal, friction, rolling resistance, restitution) stay the CONTACT anchors — Box2D's fixed anchors for the
  Jacobians.
- Why four vectors and not two: a body's `position` advances at every sub-step (`SoftStepSolver::step()`, step 4), so
  the core anchors are fixed once by `prepare()`, like the contact anchors; the world cores carry them from the narrow
  phase to `prepare()`.
- A side that is not round has its core = its contact point: the same floats as its anchor, so a box's numbers are
  unchanged to the bit (36 bench stations without a round body identical on every cycle).
- The internal-edge correction (`21-internal-edges.md`) keeps a corrected point's POSITION and projects its depth:
  the core of a corrected point is still the core under it, exact — the reason this core comes from the model and not
  from a radius along the normal (a convention the corrected points do not hold).

## Measured (Linux, 2026-12-18 — run `../../rundb/2026-12-18-rtx-3070-ti-rolling-ball-round-core.md`)

- The rolling ball rides at its height at rest (0.49972 m) at 5, 10, 20 and 40 m/s, its end-of-cycle vertical
  velocity 0 (at most +0.0099 m/s, one hop at a cell diagonal at 10 m/s), its speed and its lane kept (z exact at 5,
  20 and 40 m/s; 2.3 mm over 107 m at 10 m/s, from that one hop).
- A real separation still separates: the ridge ball leaves the ridge on its tangent and flies; on a 5° slope it rises
  at exactly v × sin 5° (before: 11 % less, sinking into the slope).
- The bench: 36 stations identical to the bit, 22 differ — every one a ball, or a body a ball or a walker's capsule
  meets. The rolling balls roll further (nothing brakes a free roll any more).
- The city replay: the same digests on its 983 cycles, the replay it writes identical to the byte to the one before
  (no round body in contact in the city).

## Against other engines (their public sources, read 2026-12-18; none run on this scene)

- **Box2D** v3.1 / v3.2 (`src/contact_solver.c`): the formula this solver started from, every shape's anchor turned
  with its body — a circle's separation moves with its spin. The engine is now ABOVE it on round shapes.
- **PhysX**, temporal Gauss-Seidel solver (`DyTGSContactPrep.cpp`; Unity's built-in 3D physics integrates PhysX):
  the angular motion enters the separation to the first order (`ra × n`): a sphere is exact, a box's corner loses the
  second-order term. The engine is exact for a sphere and a capsule AND keeps a box's second order: equal on round
  shapes, better on boxes. Its projected Gauss-Seidel solver was not read.
- **Jolt** (`ContactConstraintManager.cpp`): the velocity bias is set once when the constraint is prepared and not
  followed between the velocity iterations; its position pass turns the body-local points beyond a 2 cm slop.
  Different design; no spin term in the velocity solve.
- **Chaos** (UE5): not read (Epic's licence); its public API reference does not describe this level.

## On the three OS (2026-12-18)

Windows (MSVC, Release and Debug) and macOS (AppleClang, arm64) build it without a warning and compute the same
physics as Linux to the bit: the 58 bench stations on every common cycle (the 22 with a ball included), and the drive
over the city's relief replayed to the same digests. Run
[`../../rundb/2026-12-18-multi-round-core-three-os.md`](../../rundb/2026-12-18-multi-round-core-three-os.md).

## Not proven

- AMD hardware; the engine under a sanitizer.
- A ball on the GROUND's relief (the bench's ground is flat; the city's drive holds no round body).
- A DYNAMIC capsule rolling about its axis, and a point model: no bench station holds one (the walkers' capsules are
  kinematic).

## Traps

- **The contact point sits in the margin-inflated gap**: halfway between B and A inflated by the speculative margin
  (0.02 m), 1 cm inside B. A ball's rolling radius, as the solver sees it, is its radius + 1 cm: a ball launched
  rolling (v = ωR) turns 0.55 % of its spin into speed in its first cycles (0.5 m ball). Older than this change, not
  fixed by it: item `speculative-margin-lowers-the-contact-point`.
- **A ball stopped by a wall may roll back, and never sleep**: `BenchGroundRoll` lands from its climb up the wall with
  its spin gone and the wall's push-out velocity (0.036 m/s) left; a pure roll with no drag and no rolling resistance
  keeps it, and the sleep test (linear under 0.05 m/s AND angular under 0.05 rad/s, whatever the size) never passes
  at 0.071 rad/s. Before this change it landed with a forward spin that brought it back to the wall.
- **Compare the round stations by their physics, not their bits**: every station with a ball moved; a box station
  that moves is a regression.
- **A speculative contact that never closes is a symptom, not a cause**: forbidding a touching contact to become
  speculative within a step would glue a body that really leaves (a box tipping off an edge, a ball over a ridge) —
  the fix was to measure the separation right, not to hold the contact.
- **A station that measures a roll has NO angular drag** and is launched with its spin (`BenchGroundRoll`): the
  bench's usual 0.05 outweighs the ground's friction torque above about 12 rad/s, where this defect was 4 mm only.
