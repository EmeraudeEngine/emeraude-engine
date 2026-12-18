---
id: speculative-margin-lowers-the-contact-point
title: A contact point sits in the gap of the shape inflated by the speculative margin — 1 cm inside the other body, every lever arm 1 cm off
status: open
priority: high
scope: Scenes/Scene.physics.cpp (appendManifold), Physics/NarrowPhase (shape A inflated by the margin)
opened: 2026-12-18
tags: [physics, contacts, solver, friction, rolling, defect]
---

# A contact point sits in the gap of the shape inflated by the speculative margin — 1 cm inside the other body, every lever arm 1 cm off

## Why

Measured 2026-12-18 on the testbed's physics bench (run
[`../rundb/2026-12-18-rtx-3070-ti-rolling-ball-round-core.md`](../rundb/2026-12-18-rtx-3070-ti-rolling-ball-round-core.md),
observation 4): a 0.5 m, 1 kg ball launched ROLLING (v = ωR, no drag) on the flat ground runs 0.55 % faster than it
was launched within its first cycles, at 5, 10, 20 and 40 m/s, its spin slowing as much (40 → 40.219 m/s, 80 →
78.88 rad/s), its angular momentum about the contact kept. The solver's rolling radius is 40.219 / 78.88 = 0.5099 m,
not the ball's 0.4997 m.

**Mechanism**: the narrow phase inflates shape A by the speculative margin (`SoftStepSolver::SpeculativeMargin`,
0.02 m: `NarrowPhase`'s `toWorldShape()`) so that a pair within the margin yields points, and emeraude-base's
generators place a point HALFWAY between the two surfaces (`ContactPoint`; `SphereTriangle`:
`(centre + normal × radius + closest) / 2`) — here between B and the INFLATED A. `appendManifold()` corrects the
separation (margin − depth) but not the position: the point sits margin / 2 = 1 cm past the true halfway point,
inside B. Every lever arm taken from it (the friction, the rolling resistance, the restitution, the normal impulse off
a box's face) is off by that 1 cm along the normal:

- a ball's rolling radius is R + 1 cm: 2 % at R 0.5 m, 20 % at R 5 cm (a marble's spin and travel would disagree by a
  fifth);
- a box sliding on its face feels its friction 1 cm under that face: a tipping torque too large by 1 cm × the friction
  force.

Older than the round core (doc 22): before it, the sinking 0.5 m ball's rolling radius read 0.4957 m (its centre at
0.4713 m plus 0.0244 m), the same half-margin past the halfway point.

**Parity**: Box2D (v3.1 / v3.2, `b2CollideCircles()`, read 2026-12-18) places a circle's point halfway between the
REAL surfaces and tests the speculative distance apart; the engine is below it here. PhysX and Jolt were not read on
this point; Chaos is not read (Epic's licence).

## What remains

- [ ] Owner decision — WHICH fix:
  - move each point back by margin / 2 along the normal in `appendManifold()`: exact for a sphere, a capsule, a point
    model and a box's FACE contact; approximate for a box's edge or corner contact (a box is inflated by the margin on
    each of its axes: its corner moves by up to √3 × the margin);
  - the generators take the speculative distance apart from the shapes (Box2D's way): exact for every shape, every
    generator of emeraude-base touched, the margin's meaning changed.
- [ ] Proof: `BenchGroundRoll` (and the probe of run `2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin` at 10, 20,
  40 m/s) keeps its launch speed and v = ωR; the box stations moved by design — compare their physics (tipping,
  sliding, stacking, sleep cycles); the city replay compared, re-recorded on the three OS if it moves.

## ⚠️ Traps

- The separation is already right (margin − depth): only the POSITION is off. Do not shift the separation with it.
- An internal-edge corrected point keeps its position (doc 21): the same shift applies to it.
- The round core (doc 22) is the closest point of the round shape's axis to the contact point: a point moved along
  the normal keeps the same core for a sphere and for a capsule's side contact.

## References

- `Scenes/Scene.physics.cpp`: `appendManifold()`; `Physics/NarrowPhase.cpp`: `toWorldShape()` (the margin);
  emeraude-base `Math/Space3D/Contacts/ContactManifold.hpp` (`ContactPoint`: halfway between the two surfaces),
  `Math/Space3D/Contacts/SphereTriangle.hpp`.
- [`../subsystems/physics/22-round-core-separation.md`](../subsystems/physics/22-round-core-separation.md) § Traps.
- E. Catto, Box2D (MIT, github.com/erincatto/box2d): `src/manifold.c` (`b2CollideCircles()`), tags v3.1.0 and v3.2.0.
  Ideas only, no code taken.
