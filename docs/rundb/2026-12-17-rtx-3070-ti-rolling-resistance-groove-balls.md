---
id: 2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls
title: The rolling resistance in the soft-step solver — two of the three groove balls sleep, the third keeps drilling (A/B)
date: 2026-12-17
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10 (log: 'GA102 [GeForce RTX 3070 Ti]', driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@531c99a4 (+ the uncommitted contact refactor; + 0.05 rolling resistance on Actor::Ball and the groove balls for the B side)
  emeraude-engine: develop@b1c1f060 (+ the uncommitted contact refactor; + the uncommitted rolling resistance for the B side)
  emeraude-base: develop@687e1b5
idle: false
supersedes: []
tags: [physics, rolling-resistance, contact, sleep, groove, physics-bench, collision-debug, soft-step-solver]
---

# The rolling resistance in the soft-step solver — two of the three groove balls sleep, the third keeps drilling (A/B)

## Goal

Item `ball-against-a-wall-keeps-spinning-and-never-sleeps` (owner decision 2026-12-17: a rolling resistance in
`SoftStepSolver`, Box2D v3's model). Does a rolling resistance of 0.05 on the groove balls of `collision-debug` (row
10: a ball wedged between the world box's +X wall and a mesh slope 60°, 75°, 85° steep, the groove descending 20°)
put them to sleep, and does it leave every other station identical to the cycle?

The mechanism (B side): per manifold, the relative angular velocity of the two bodies IN THE TANGENT PLANE (both
tangents) is driven to 0 by an angular impulse bounded by a disc of radius `rollingResistance × max(rolling radius A,
B) × Σ normal impulses` (the torque μr · r · N over the sub-step), solved after the manifold's points in both passes,
warm-started from the contact cache. The rolling radius is a sphere's or a capsule's (`NarrowPhase::coreRadius()`),
0 for every other shape. The pair's coefficient is the larger of the two (`ContactProperties::combine()`). The spin
about the contact normal is NOT resisted (Box2D v3 is 2D: it has no such axis).

## Setup

- A = the refactor's AFTER run, copied (`2026-12-17-rtx-3070-ti-physical-material-refactor-bench`: no rolling
  resistance anywhere, 30 s window). B = one launch of the worktree Release tree with the rolling resistance (built
  with 0 error, 0 warning), 60 s window (`--duration 60`): compared at the 1800 common cycles, B's last 1800 read alone.
- `--load-demo collision-debug`, `--disable-settings-autosave`, `--enable-log=<scratch>`, ports 7780 / 17779,
  `--window-less`, `--set-vk-layers=` (no rendering verification), sound into a wave file, cef cache in the scratchpad.
- Sampling: projet-alpha `tools/physics-bench.py --port 7780 --duration 60 --out <run>.json`, then `--compare`.
- The machine was not idle (load average 10-13: this session's builds had just ended, other sessions unknown); the
  comparison is per physics cycle, independent of the load.

## Results

| | Stations | Identical to the cycle | Diverging |
|---|---|---|---|
| B vs A | 52 | **49** | the three groove balls, from cycle 62 (A, B) and 203 (C) |

The groove balls (|v| in m/s, |ω| in rad/s; the recording starts at cycle 60):

| Ball (slope) | A: no rolling resistance | B: rolling resistance 0.05 |
|---|---|---|
| A (60°) | awake to the end: \|v\| 0.0215, \|ω\| 0.155, constant from cycle 360 | **awake to the end (cycle 3660)**: \|v\| 0.0120, \|ω\| 0.087, constant from cycle 360 |
| B (75°) | awake to the end: \|v\| 0.0055, \|ω\| 0.078 | **asleep from the first recorded cycle** (60), y 7.85 |
| C (85°) | leaves the slope, asleep on the ground at cycle 865 | leaves the slope, asleep on the ground at cycle 793 |

Ball A's angular velocity at the end, decomposed against each contact's normal (the wall's −X, the slope's
(sin 60°, cos 60°, cos 60° · tan 20°) normalised):

| Run | \|ω\| | about the normal (spin) | in the tangent plane (roll) |
|---|---|---|---|
| A | 0.1550 | 0.1492 | 0.0422 |
| B | 0.0867 | 0.0834 | 0.0236 |

(the same against both normals: ω lies near their bisector.)

Each run's log holds exactly one `[Error]` (no audio input device in the wave-file mode: expected). The captures
folder is unchanged (328 files).

## Observations

- The rolling resistance alone halves ball A's creep (0.0215 → 0.0120 m/s) but does not stop it: ~96 % of its
  rotation is a SPIN about each contact's normal (it drills into both surfaces), which the tangent-plane constraint
  does not see by design. The remaining roll (0.024 rad/s) is what the resistance acts on.
- The steady state is constant to four digits over 55 s: a terminal speed, not a slow decay.
- Every station that declares no rolling resistance is bit-identical: the constraint costs nothing when the lever is
  0 (`rollingLever > 0` gates the solve and the warm start).
- The torsion probe that follows (run `2026-12-17-rtx-3070-ti-torsion-probe-groove-balls`) puts ball A to sleep.

## References

- Engine item `docs/todo/ball-against-a-wall-keeps-spinning-and-never-sleeps.md`; physics doc 20
  (`docs/subsystems/physics/20-physical-material-and-contact.md`).
- Box2D v3 (Erin Catto, MIT): `contact.c` `b2UpdateContact()` (max of the two coefficients × the larger radius),
  `contact_solver.c` (the rolling impulse clamped to ± resistance × Σ normal impulse, warm-started).
- Earlier run: `2026-12-17-rtx-3070-ti-physical-material-refactor-bench` (side A).
