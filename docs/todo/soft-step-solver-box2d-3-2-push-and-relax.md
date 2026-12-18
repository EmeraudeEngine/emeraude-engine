---
id: soft-step-solver-box2d-3-2-push-and-relax
title: The contact solver follows Box2D v3.1's two passes — Box2D v3.2 split them into a soft push and a rigid relax with the friction
status: open
priority: unranked
scope: Physics/SoftStepSolver (step, solveContacts)
opened: 2026-12-18
tags: [physics, solver, contacts, friction, reference]
---

# The contact solver follows Box2D v3.1's two passes — Box2D v3.2 split them into a soft push and a rigid relax with the friction

## Why

`Physics::SoftStepSolver` follows Box2D v3's soft step (its header cites Solver2D and Box2D v3 `contact_solver.c`,
`solver.c`). In each of its four sub-steps `SoftStepSolver::step()` runs `solveContacts()` twice — with the soft bias,
then without it (the relax) — and BOTH passes solve the normal, the friction on the Coulomb disc and the rolling
resistance. That is Box2D v3.1.0: its solver calls `b2SolveOverflowContacts( context, useBias )` in the biased stage
and again in the relax stage.

Box2D v3.2.0 (released 2026-10-19; read at its tag on 2026-12-18) splits them:
- the biased stage calls `b2PushContacts_Overflow()` — its comment: "Solve the non-penetration constraints with the
  soft bias. No friction and no restitution.";
- the relax stage calls `b2SolveContacts_Overflow()` — "Solve contacts: normal, friction and rolling resistance." —,
  its normal rigid, with a speculative bias only ("zero when overlapped").

So the friction and the rolling resistance are solved once per sub-step, against the relaxed normal impulse, where
this engine solves them twice. The release notes do not name this change. What it would change here — the rest, the
slides, the rolling, the stacks, the cost of a step — was NOT measured.

The other references (their public sources; none was run): Jolt solves the friction in every velocity iteration,
BEFORE the non-penetration, bounded by the previous iteration's normal impulse ("non-penetration is more important
so is solved last", `ContactConstraintManager.cpp`). PhysX (Unity's built-in 3D physics) and Chaos (Unreal Engine 5)
were not read on this point. The question this item asks is whether the engine follows its own reference's latest
structure, and what that buys.

Found while reading Box2D for item `rolling-ball-rides-lower-with-its-spin` (owner, 2026-12-18: an item, not ranked,
nothing changed now).

## What remains

- [ ] Owner ranking.
- [ ] An A/B on the physics bench (`collision-debug`, `tools/physics-bench.py`, by cycle): the v3.2 structure against
  today's — the rest heights, `BenchGroundSlide` (23.06 m today, theory 23.07 m), the rolling stations, the stacks
  (`BenchStackA` – `E`), the cars — and the solver's time per step (Ave Performus: ≥ 5 %, median of ≥ 5 runs). The
  behaviour is the owner's call.
- [ ] If adopted: the `city` replay reference re-recorded and replayed on the three OS (every impulse changes).

## ⚠️ Traps

- Every station moves with such a change: compare the physics (height, distance, sleep cycle), not the bits.
- The relax pass is where a speculative contact is solved rigidly: moving the friction there changes what a body
  feels in its first sub-step of contact (a landing, a bounce).

## References

- E. Catto, Box2D (MIT, github.com/erincatto/box2d): `src/solver.c` and `src/contact_solver.c` at tags v3.1.0 and
  v3.2.0; the v3.2.0 release notes. J. Rouwe, Jolt Physics (MIT, github.com/jrouwe/JoltPhysics):
  `Jolt/Physics/Constraints/ContactConstraintManager.cpp`. Ideas only, no code taken.
- `Physics/SoftStepSolver.cpp`: `SoftStepSolver::step()`, `SoftStepSolver::solveContacts()`.
- `docs/subsystems/physics/02-physics-specific-rules.md` § 4 (the solve).
