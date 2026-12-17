---
id: physics-body-pinned-on-the-boundary-never-sleeps
title: A body pinned on the scene's boundary keeps a velocity and never goes to sleep
status: in-progress
priority: high
scope: Scenes/Scene.physics.cpp
opened: 2026-11-24
tags: [physics, defect, measured]
---

# A body pinned on the scene's boundary keeps a velocity and never goes to sleep

## Why

Found on 2026-11-24 while re-measuring "bodies never come to rest on generated terrain" (closed that day: they do,
`docs/physics-overhaul.md` § E). `balls-of-steel --demo-options balls=5,ground=diamond-square`, engine `develop` 94632582, each ball read every
second for 120 s with `SceneManagerService.getNodePhysics()`: two of the five balls rolled to the scene's edge and
stayed there, at Z = 127.5 — the 128 m boundary less their 0.5 m radius.

- Their position is constant to the fourth decimal for the last 40 s (X, Y and Z).
- They report a constant speed all that time: 0.664 and 0.407 m/s, mostly downward (−0.64 and −0.39 on Y), with an
  angular velocity of about 0.8 rad/s.
- `grounded: false`, `groundedSource: None`, `simulationPaused: false`: they are never put to sleep, so the physics
  steps them on every cycle for as long as the scene lives. The three balls that stopped elsewhere are paused.

⚠️ The first reading blamed `Scene::clipInsideBoundaries()`: it had no caller (removed 2026-12-16). The real path was
step 7 of `Scene::resolveCollisions()`: `accumulateBoundaryCorrection()`, then `applyCollisionResponse()`, which
BOUNCED the body with its own restitution (0.85 for a ball) and no friction, after the solver, at every step. The solver
pushed a pile against the wall, the bounce gave the energy back: 544 balls of 1000 still awake after 90 s, every one
within 3 m of a wall (census of 2026-12-16).

Owner decision (2026-12-16): the walls are SOLVER CONTACTS — six half-spaces of the static world (base
`Contacts/HalfSpace.hpp`, `NarrowPhase::generateHalfSpace()`, step 3b) and obstacles of the continuous collision
(`NarrowPhase::sweepHalfSpace()`, step 4b); step 7 is a position-only safety net. Done in a worktree: 5 balls awake at
90 s, 1 at 240 s (rolling down a groove) (`docs/subsystems/physics/02-physics-specific-rules.md` step 3b).

## What remains

- Land the change (base, engine), the logic-thread A/B and the run file
  (`docs/rundb/2026-12-16-rtx-3070-ti-world-box-walls-sleep.md`), then the peers (macOS, Windows): the base tests and a
  census on `balls-of-steel`. Delete this item after them.

## References

- `docs/physics-overhaul.md` § E (the measurement of 2026-11-24).
- Engine item `physics-octree-drops-an-entity-outside-the-boundary` (another defect of the same boundary).
