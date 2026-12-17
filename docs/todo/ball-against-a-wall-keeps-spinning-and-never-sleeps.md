---
id: ball-against-a-wall-keeps-spinning-and-never-sleeps
title: A ball wedged between a wall and a steep slope keeps spinning about the wall's normal and never sleeps
status: blocked
priority: high
scope: Physics/SoftStepSolver (friction), Scenes/Scene.physics.cpp (steps 3b, 4, 8)
opened: 2026-12-17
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

- The owner decides (options in the 2026-12-17 report): a rolling resistance in `SoftStepSolver` (Box2D v3's
  `rollingResistance` is the reference), a sleep test on the body's surface speed (Box2D v3: `sleepThreshold` against
  `max(|v|, |ω| · maxExtent)`), both, or none (the ball moves, it is right to stay awake).
- Then the stations again (`BenchGrooveBallA/B/C` asleep, or the decided behaviour), the census, `physics-bench`.

## References

- Run `2026-12-16-rtx-3070-ti-world-box-walls-sleep` (the census, its § Observations).
- `docs/subsystems/physics/02-physics-specific-rules.md` step 3b and step 8 (the sleep thresholds).
- `Actor::Ball` (projet-alpha `src/Actor/Ball.cpp`): radius 0.5 m, bounciness 0.85, stickiness 0.15, angular drag 0.5.
