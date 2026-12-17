---
id: ball-against-a-wall-keeps-spinning-and-never-sleeps
title: A ball wedged between a wall and a steep slope keeps spinning about the wall's normal and never sleeps
status: blocked
priority: high
scope: Physics/SoftStepSolver (friction), Scenes/Scene.physics.cpp (steps 3b, 4, 8)
opened: 2026-12-17
blocked-by: [physical-material-carries-the-contact]
tags: [physics, sleep, friction, rolling, defect, measured]
---

# A ball wedged between a wall and a steep slope keeps spinning about the wall's normal and never sleeps

## Why

Found on 2026-12-16 by the census that verified the world box's walls as solver contacts (run
`docs/rundb/2026-12-16-rtx-3070-ti-world-box-walls-sleep.md`, engine 9513680a): `balls-of-steel --demo-options
balls=1000`, 240 s after the load, 999 balls asleep and ONE awake:
- alone (no ball within 1.2 m), against the wall at z = 127.5, on a terrain slope steeper than 45° (`grounded: false`,
  `groundedSource: None`);
- linear velocity (-0.0108, -0.0092, 0) m/s: it moves down the groove between the wall and the slope, 0.23 m in 10 s;
- angular velocity (-0.018, 0.021, 0.171) then (-0.018, 0.021, 0.173) rad/s 10 s later: a spin about the WALL'S NORMAL
  (Z), constant, over the 0.05 rad/s sleep threshold (`SleepAngularSpeed`).

The same census on Apple M6 (macOS, same heads, 2026-12-17, run `2026-12-17-apple-m6-world-box-walls-validation`):
the 1000 balls asleep at 240 s, none at a wall. The pile is chaotic (floating-point differences between compilers and
CPUs diverge it), so the groove case did not form there: absent on one platform proves nothing; reproduce it on purpose.

The owner ranked it high (2026-12-17).

⚠️ The spin is not left over: `Actor::Ball` sets an angular drag of 0.5 (half of ω lost per logic cycle,
`MovableTrait::updateSimulation()`), which would stop a free spin in a few cycles; the contacts' friction gives it back
every cycle from the rolling motion (below). The first reading (2026-12-16, in the run file and once in
`docs/subsystems/physics/02-physics-specific-rules.md` step 3b) — "a point contact has no torsional friction, nothing
brakes it" — was wrong.

⚠️ **A relaunch does not reproduce it.** The census again on Linux (2026-12-17, same code, engine 9513680a): 1000
balls asleep at 240 s. `balls-of-steel` draws its balls' positions from the scene's `floatRandomizer()`, a
`Base::Randomizer` built WITHOUT a seed (`std::random_device`): every launch is another pile. The groove case is a rare
draw, so it is reproduced on purpose, never by relaunching the demo.

## Reproduced (2026-12-17) — the ball ROLLS down the groove

projet-alpha `collision-debug` row 10, stations `BenchGrooveBallA/B/C`: the wall at x = +100, a one-sided mesh slope
facing it (60°, 75°, 85°), its line on the wall descending 20° along +Z, balls-of-steel's ball dropped above the groove.
`physics-bench --duration 60` (RTX 3070 Ti, Release, engine 9513680a; the 49 older stations identical to the cycle):

| Station | Slope | From cycle ~300 to 3659 | v (m/s) | ω (rad/s) | v / ω (m) | r · sin(wedge / 2) (m) |
|---|---|---|---|---|---|---|
| A | 60° (wedge 30°) | creeps down the groove, constant, awake | 0.0215 | 0.155 | 0.139 | 0.129 |
| B | 75° (wedge 15°) | creeps down the groove, constant, awake | 0.0055 | 0.078 | 0.071 | 0.065 |
| C | 85° (wedge 5°) | slides down WITHOUT turning (ω = 0), leaves the slope, asleep at cycle ~900 | — | — | — | — |

v / ω is the distance from the centre to the line through the two contact points, as rolling without slip on both
surfaces requires (the grade tilts it slightly): **the ball rolls, about the line through its two contacts, down the
groove.** It is a real motion, not injected energy: a ball does roll down a V-groove, and static friction does not stop a
roll. Its speed is constant because the angular drag (0.5 of ω lost per cycle, a VISCOUS term) balances gravity: a
terminal speed, never zero — on a groove that does not end, the ball never stops and never sleeps (A's linear speed
0.0215 and B's angular speed 0.078 are over the thresholds). In C the two contacts are almost opposite: their friction
torques cancel and the ball slides, unturned.

What a real ball has and the engine does not: a ROLLING RESISTANCE bounded by the load (a torque up to μr · N · r,
independent of the speed: Coulomb-like), which stops a ball on a gentle enough slope. A viscous drag only slows it.

## What remains

- Owner decision (2026-12-17): a ROLLING RESISTANCE, Box2D v3's model in 3D (a torque impulse against the relative
  angular velocity off the normal, bounded by μr · r · ΣN), for the rolling shapes (sphere, capsule), combined as the
  larger of the two; `Actor::Ball` and the groove stations at 0.05. It lives in the physical material: item
  `physical-material-carries-the-contact` first (owner: "on rétablit les propriétés de surface au premier plan").
- Then the stations again (`BenchGrooveBallA/B/C` asleep, or the decided behaviour), the census, `physics-bench`.
- Measured 2026-12-17 in a worktree (uncommitted; runs `2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls`,
  `…-torsion-probe-groove-balls`, `…-groove-ball-angular-drag-probe`): the rolling resistance (tangent plane, 0.05)
  puts B to sleep at once and leaves the 49 other stations identical to the cycle; A still creeps at a terminal speed
  (0.0120 m/s), which is the ANGULAR DRAG's: `ω ← ω · (1 − c)` per 60 Hz cycle, 41.6 /s at c = 0.5. At c = 0.05 A rolls
  down the groove at 0.144 m/s and nearly leaves the slope in 60 s. A torsion bounded like the roll (a probe, removed)
  also stops A, but only through an unphysical 2.5 cm lever. Owner decision (2026-12-17): lower the angular drag of
  `Actor::Ball` and of the stations to 0.01, no torsion. Then the three stations sleep (A rolls off and sleeps on the
  ground at cycle 1258, B at once, C on the ground).
- Left: the balls-of-steel census with the new values, the gate, the owner's commit, the peers.

## References

- Run `2026-12-16-rtx-3070-ti-world-box-walls-sleep` (the census, its § Observations).
- `docs/subsystems/physics/02-physics-specific-rules.md` step 3b and step 8 (the sleep thresholds).
- `Actor::Ball` (projet-alpha `src/Actor/Ball.cpp`): radius 0.5 m; until 2026-12-17 bounciness 0.85, stickiness 0.15,
  angular drag 0.5; since, its material's contact (restitution 0.85, friction 0.15, rolling resistance 0.05) and an
  angular drag of 0.01 (owner decision, run `2026-12-17-rtx-3070-ti-groove-balls-rolling-resistance-and-light-angular-drag`).
