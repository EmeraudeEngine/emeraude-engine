---
id: 2026-12-16-rtx-3070-ti-world-box-walls-sleep
title: The world box's walls as solver contacts — the bodies against a wall fall asleep (balls-of-steel census, A/B)
date: 2026-12-16
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10 (log: 'Driver version : 620.70.10', device 'NVIDIA GeForce RTX 3070 Ti')"
build: Release
heads:
  projet-alpha: main@6e6cec07
  emeraude-engine: develop@59d61103 (+ the uncommitted walls change for the AFTER side)
  emeraude-base: develop@e2597dc (+ the uncommitted Contacts/HalfSpace.hpp for the AFTER side)
idle: true
supersedes: []
tags: [physics, sleep, boundary, world-box, half-space, continuous-collision, logic-thread, balls-of-steel, determinism, physics-bench]
---

# The world box's walls as solver contacts — the bodies against a wall fall asleep (balls-of-steel census, A/B)

## Goal

Item `physics-body-pinned-on-the-boundary-never-sleeps`: do the balls of `balls-of-steel` that end against the scene's
boundary fall asleep once the six walls of the world box are contacts of the solver (owner decision, 2026-12-16)
instead of a clip + bounce after it? And what does it change for the logic thread?

BEFORE = step 7 of `Scene::resolveCollisions()` clipped every body past a wall and bounced it with `applyCollisionResponse()`
(its own restitution, no friction), at every step. AFTER = step 3b gives the solver one half-space manifold per wall
within the speculative margin (base `Contacts/HalfSpace.hpp`, `NarrowPhase::generateHalfSpace()`); step 7 only moves a
body found more than the margin past a wall back onto it (position only).

## Setup

- Every launch: `--load-demo balls-of-steel --demo-options balls=<N>` (default ground, diamond-square, boundary 128 m),
  `--disable-settings-autosave`, `--enable-log=<scratch>`, ports 7780 / 17779, `--window-less`, no validation layer
  (`--set-vk-layers=`: no rendering verification), sound into a wave file (`ALSOFT_DRIVERS=wave`), a memory cap of 8 GB.
  BEFORE = the shared Release tree at the heads above; AFTER = a worktree Release tree, same heads plus the change.
- **Full census** (1000 balls): after the load and a settle (90 s or 240 s wall clock), every root node read twice,
  10 s apart, with `SceneManagerService.getNodePhysics()`; a ball "at a wall" = within 1 m of |X| or |Z| = 128.
- **Sampled census** (5000 balls; reading 5000 nodes through the console took 37 min and timed out once the logic thread
  saturated): 64 balls drawn at random (seed 1) recorded on the logic thread for one cycle (`recordNodePhysics`,
  `savePhysicsRecording`) at 90, 180 and 300 s after the load.
- **Logic-thread A/B** (5000 balls): the MDI performance tool (`mdi_perf.py`, MDI off, VSync off, no frame limit, GPU
  profiler on, settings copy), settle 180 s, window 10 s, three alternated BEFORE / AFTER pairs; per-thread CPU from
  `/proc/<pid>/task/<tid>/schedstat`.

## Results

### Full census, 1000 balls

| | settle | paused | paused at a wall | awake | awake at a wall |
|---|---|---|---|---|---|
| BEFORE | 90 s | 456 | 2 | **544** | 351 |
| AFTER | 90 s | 992 | 303 | **8** | 7 |
| AFTER | 240 s | 1000 | 345 | **0** | 0 |

- BEFORE: every awake ball within 3 m of a wall (351 against it, the other 193 piled on those), 0.9 to 1.55 m/s while
  moving 0 to 0.17 m in 10 s (they vibrated in place), angular speed about 0.9 rad/s; most `grounded: false`. All still
  awake in the second read.
- AFTER, 90 s: the seven awake at a wall are wedged between the wall and a terrain slope steeper than 45°
  (`grounded: false`), rolling down that groove at 0.006 to 0.046 m/s (0.09 to 0.9 m in 10 s); one rolling at
  0.125 rad/s keeps the island of its neighbours awake. At 240 s they have reached the bottom and sleep.

### Sampled census, 5000 balls (64 balls)

| side | at 90 s | at 180 s | at 300 s |
|---|---|---|---|
| BEFORE | cycle 1017, 64 awake | cycle 1682, 64 awake | cycle 2390, 58 awake |
| AFTER | cycle 1118, 64 awake | cycle 1499, 64 awake | cycle 2029, 64 awake |

The scene runs 6 to 8 physics cycles per second instead of 60: after 300 s of wall clock it has simulated 34 to 40 s,
and the balls are still falling and piling up on both sides.

### Logic-thread A/B, 5000 balls (three alternated pairs)

| side | logic thread (ms of CPU per s) | frames per s | render thread (ms per frame) |
|---|---|---|---|
| BEFORE | 970.4 / 969.0 / 970.4 — mean 969.9 | 371.5 / 372.9 / 368.1 | 2.69 / 2.68 / 2.71 |
| AFTER | 978.5 / 978.4 / 978.4 — mean 978.4 | 365.2 / 366.0 / 368.0 | 2.74 / 2.73 / 2.72 |

0 VUID (no layer), one `[Error]` per run (no audio input device in wave mode), exit 0 everywhere.

### Determinism: `physics-bench`, BEFORE against AFTER (2026-12-17)

`collision-debug` launched by hand with the test switch set (the bench's `--launch` lacks it: projet-alpha item
`physics-bench-launch-misses-the-test-switch-set`), sampled by `tools/physics-bench.py --port 7780` (engine-side
recorder, cycles 60 to 1859), then `--compare`.

| AFTER version | stations identical to the cycle | stations differing |
|---|---|---|
| first (walls as contacts only) | 46 of 49 | BenchBulletBall, BenchBulletBox, BenchBulletTurnedBox, from cycle 219 |
| final (walls in the continuous collision too) | 46 of 49 | the same three, from cycle 219 |

The three bullets fly without gravity at 40 m/s into the boundary at x = -100 (restitution 0.3):
- BEFORE: clipped onto the wall and bounced at cycle 217 (-40 → +12 m/s), no rotation.
- First AFTER: the safety net put them back ON the wall with their velocity at 217, the contact bounced them at 218;
  the face-on box left at +12 m/s with a 1.53 m/s lateral drift and -10.1 rad/s about X (sequential impulses on its four
  corners in one step). The ball: the same bounce, a step later.
- Final AFTER: bounced at cycle 217 like BEFORE, 5 mm short of the wall (x -99.895 against -99.9: the sweep's slop),
  no rotation. The 0.005 m offset carries on (the "differing" samples, max 0.19 m for the ball by the end, after its
  later bounces); the box no longer picks the 0.17 m/s vertical drift BEFORE gave it at its next impact (the thin wall,
  6 m/s, a plain contact), and gets a 0.23 m/s lateral one at its last impact on the boundary (6 m/s, a plain contact).

### Full census on the final version, 1000 balls

| settle | paused | paused at a wall | awake | awake at a wall |
|---|---|---|---|---|
| 90 s | 995 | 342 | **5** | 5 |
| 240 s | 999 | 339 | **1** | 1 |

The five at 90 s roll down the groove between a wall and a terrain slope steeper than 45° (0.001 to 0.029 m/s,
`grounded: false`); the one left at 240 s is alone (no ball within 1.2 m), rolling down that groove at 0.014 m/s
(0.23 m in 10 s) while SPINNING at 0.17 rad/s about the wall's normal — over the 0.05 rad/s sleep threshold.

## Observations

- The defect was the bounce, not the clip: after the solver had pushed a pile against a wall, the boundary pass gave the
  approaching velocity back with the ball's own restitution (0.85), frictionless, at every step; the pile never got
  slow enough to sleep. As solver contacts, the walls give friction and a resting contact like the ground's, and the
  islands sleep (1000 of 1000 at 240 s).
- At 5000 balls the A/B shows no gain, and cannot: the logic thread is saturated BEFORE the balls settle (6 to 8
  cycles per second), so in 300 s of wall clock nothing has had the simulated time to come to rest. The logic thread
  costs 0.9 % more AFTER (978.4 against 969.9 ms per s): it is pegged at one core on both sides, and the six half-space
  tests run for the bodies near a wall only. The saturation itself is item `octree-refiling-saturates-the-logic-thread`.
- A body striking a wall now reports an impact (`NodeCollision`) like any contact; the boundary pass reported none.
- The census and the logic-thread A/B above ran on the FIRST version of the change, in which the walls were not
  continuous-collision obstacles. `physics-bench` (below) found what that cost a fast body; the walls were added to step
  4b, and the 1000-ball census was run again on that final version (below).

- A sphere against a plane touches at ONE point: a spin about the contact's normal moves that point nowhere, so no
  friction ever brakes it (no torsional friction, no rolling resistance in `SoftStepSolver`). The ball left at 240 s
  keeps 0.17 rad/s about the wall's normal, constant over 10 s (0.171 → 0.173), and stays above the sleep threshold
  for as long as it rolls; it is real motion (it descends), not the energy the former bounce injected.
- The first version's 0 awake at 240 s against the final version's 1 is two different simulations (the sweep changes
  the trajectories from the first fast impact on a wall on), not a regression of the sleep.

## References

- Engine item `physics-body-pinned-on-the-boundary-never-sleeps`; engine item `octree-refiling-saturates-the-logic-thread`.
- `docs/subsystems/physics/02-physics-specific-rules.md` steps 3b and 7; base `docs/subsystems/source-tree/17-math-space3d-contacts.md` § Half-spaces.
- Earlier runs: `2026-12-16-rtx-3070-ti-mdi-performance` (the logic thread at ~960 ms per s from 5000 balls),
  `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`.
