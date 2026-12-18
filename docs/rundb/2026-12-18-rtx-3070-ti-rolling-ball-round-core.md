---
id: 2026-12-18-rtx-3070-ti-rolling-ball-round-core
title: A round shape's separation followed by its core — the rolling ball at 5, 10, 20 and 40 m/s, the whole bench and the city replay, before and after
date: 2026-12-18
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9, GCC 14.2.0"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@418f05d6 (+ for the 10, 20 and 40 m/s launches only, the TEMPORARY probe of run 2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin, removed after them, the source back to its bytes by sha256, never committed)
  emeraude-engine: develop@e8ecbd54 + the uncommitted change measured here (five files, § Setup)
  emeraude-base: develop@ef41910
idle: unknown
supersedes: []
tags: [physics, solver, contacts, sphere, capsule, rolling, soft-step, bench, replay]
---

# A round shape's separation followed by its core — the rolling ball at 5, 10, 20 and 40 m/s, the whole bench and the city replay, before and after

## Goal

The fix of item `rolling-ball-rides-lower-with-its-spin` (owner, 2026-12-18: "the core of the model" — the engine
takes each round side's core from its collision model, the solver follows the separation by that core, a box keeps
exactly its anchor). Four questions:

1. Does a rolling ball now ride at its height at rest, with no vertical velocity left, at 5, 10, 20 and 40 m/s?
2. Does a real separation still separate (a ball leaving a ridge)?
3. Does every station without a round body stay identical TO THE BIT, cycle by cycle?
4. What else moves, and the city replay?

## Setup

- The change (engine, uncommitted at the time of the run): `Physics::NarrowPhase::roundShape()` (new: a sphere, a
  capsule or a point model as a world capsule, nothing for a box or a mesh); `Physics::SoftStepSolver::Point` gains
  `coreA` / `coreB` (the world core point under the contact, or the contact point for a side that is not round) and
  `coreAnchorA` / `coreAnchorB` (those minus each body's position, computed by `prepare()`); `prepare()` computes the
  adjusted separation and `solveContacts()` follows the separation with the core anchors (the lever arms keep the
  contact anchors); `Scenes/Scene.physics.cpp`: `appendManifold()` takes a `ContactSides` (bodies, keys, each side's
  round shape) and sets each point's cores at the four sites (ground, mesh, body pair, world walls).
- The build: Release, GCC 14.2.0, 0 error, 0 warning.
- The bench: the testbed's `collision-debug` demo, `tools/physics-bench.py --port 7780 --duration 90` — every
  physics cycle from scene cycle 60 to 5459 of its 58 stations — window-less, no validation layer, the sound sent to
  a file, the settings neither read back nor written. BEFORE: the Linux file of run
  `2026-12-18-multi-internal-edges-three-os` measured on the committed heads (148 500 240 B, sha256
  `c374e0f0…015b`). AFTER: 148 474 137 B, sha256 `e80d1b78…a108`.
- The speeds: as run `2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin` — the same probe (the launch speed of
  `BenchGroundRoll` read from the environment, its spin speed / radius), `--duration 20`, cycles 60 to 1259, one launch
  per speed. BEFORE: that run's files. AFTER (sizes, sha256): 10 m/s 32 930 130 B `207bb5a7…61a6`; 20 m/s
  32 926 753 B `d0bd3897…f99d`; 40 m/s 32 898 806 B `10f6e468…d0d1`; 5 m/s is the station's own speed, read from the
  90-second bench above.
- The city replay: the `city` demo with `replay=<the testbed's reference replay>` (983 digests, 27 162 B,
  `d7d24efd…d7e9`), window-less, the validation layer loaded (proven by `VK_LOADER_DEBUG=layer`).
- The machine's load was not checked before the launches. Nothing here is a duration: the bench and the replay are
  deterministic by cycle.

## Results

### The rolling ball (`BenchGroundRoll`, a 0.5 m, 1 kg ball, no drag, friction 0.5), the cycles it rolls before the wall

Its height at rest is 0.49972 m.

| Speed | Height before | Height after | Vertical velocity at the end of a cycle, before | After | Speed after | Lane after (z −20.3) |
|---|---|---|---|---|---|---|
| 5 m/s | 0.49612 – 0.49615 (−3.6 mm) | 0.49972 – 0.49982 | −0.0818 to −0.0805 | −0.0001 to +0.0046 | 5.027 | −20.3000 on every cycle (before: drifted 2.6 mm) |
| 10 m/s | 0.49265 – 0.49283 (−7.1 mm) | 0.49972 – 0.49990 | −0.1102 to −0.0817 | −0.0002 to +0.0099 | 10.054 – 10.055 | drifts 2.3 mm (before: −20.3000) |
| 20 m/s | 0.48362 – 0.48372 (−16.1 mm) | 0.49972 – 0.49980 | −0.1229 to −0.1223 | −0.0003 to +0.0035 | 20.110 | −20.3000 |
| 40 m/s | 0.47130 – 0.47152 (−28.4 mm) | 0.49972 | −0.1501 to −0.1220 | 0.0000 | 40.219 | −20.3000 |

The 10 m/s drift comes from ONE hop, at cycle 145 (x −65.5), where the ball crosses a cell diagonal: +0.0099 m/s
up, then −0.0001 m/s sideways kept (`[10.05463, 0.00993, -0.0001]`); the other 189 diagonals and 190 cell sides
leave it alone.

### The ridge (`BenchRidgeBall`, 8 m/s up a 5° slope over a 10° ridge)

| Cycle | Before: y, vy | After: y, vy |
|---|---|---|
| 60 (on the slope) | 2.5575, 0.652 | 2.5642, 0.734 (= 8.389 × sin 5°) |
| 106 (at the ridge) | 3.1038, 0.611 | 3.1093, 0.530 |
| 110 (flying) | 3.1213, −0.043 | 3.1215, −0.124 |
| 120 (flying) | 2.9745, −1.678 | 2.9613, −1.758 |
| 125 (landed, the far slope) | 2.8698, −0.784 | 2.8722, −0.704 (= 8.047 × sin 5°) |

It leaves the ridge on its tangent and flies ballistically (−0.1635 m/s per cycle) in both; on a slope it now rolls
ALONG it.

### The whole bench, by cycle

58 stations on both sides, 313 200 samples compared field by field:

- **36 identical to the bit on every cycle**: `BenchBoxEdge`, `BenchBoxFlat`, `BenchBoxSlider`, `BenchBulletBall`,
  `BenchBulletBox`, `BenchBulletTurnedBox`, `BenchBuriedBox`, `BenchCarFlipped`, `BenchCarIdle`, `BenchCarLowGrip`,
  `BenchCarStraight`, `BenchCarTurn`, `BenchFastBox`, `BenchGroundSlide`, `BenchMeshSlider`, `BenchPlatform`,
  `BenchPlatformBox`, `BenchPostBox`, `BenchSlopeBox`, `BenchSpinner`, `BenchStackA` to `BenchStackE`,
  `BenchStandSlope`, `BenchTipBase`, `BenchTipCube`, `BenchWalkFlat`, `BenchWalkMeshStairs`, `BenchWalkOnBox`,
  `BenchWalkPlatform`, `BenchWalkRamp`, `BenchWalkStairs`, `BenchWalkSteep`, `DynTopCube`.
- **22 differ**, each a ball, or a body a ball or a walker's capsule meets:

| Station | Largest position gap | Asleep from cycle (before → after) | Final position before → after |
|---|---|---|---|
| `BenchBallFull` | 0.0001 m | never → never | (−22.0000, 6.9812, −30.0000) both |
| `BenchBallHalf` | < 0.0001 m | 275 → 275 | (−30, 0.5000, −30) both |
| `BenchBulletAtBox` | 0.082 m | 103 → 192 | (42.802, 0.4999, 54.001) → (42.720, 0.4997, 54.002) |
| `BenchBulletPairA` | 0.214 m | 239 → 191 | x −1.395 → −1.182 |
| `BenchBulletPairB` | 0.210 m | 239 → 191 | x −0.387 → −0.177 |
| `BenchBuriedBall` | < 0.0001 m | 60 → 60 | (−14, 0.5000, −75) both |
| `BenchFastBall` | < 0.0001 m | 810 → 810 | (−30, 0.5000, −75) both |
| `BenchGrooveBallA` | 3.93 m | 1191 → 1453 | (99.287, 0.4997, −2.303) → (99.328, 0.4997, −2.981) |
| `BenchGrooveBallB` | 0.0001 m | 60 → 60 | (99.506, 7.846, 2.011) both |
| `BenchGrooveBallC` | < 0.0001 m | 823 → 823 | (99.400, 0.4999, 17.000) both |
| `BenchGroundRoll` | 1.93 m | 2311 → never | (99.498, 0.4997, −20.294) asleep → (97.570, 0.4997, −20.300) rolling at −0.0371 m/s |
| `BenchHitBox` | 0.0020 m | 103 → 103 | x 43.8043 → 43.8048 |
| `BenchMeshBall` | 5.99 m | 4216 → 4511 | (61.976, 0.4997, 32.715) → (67.963, 0.4997, 32.817) |
| `BenchMeshBullet` | 0.016 m | 713 → 713 | x −41.006 → −40.990 |
| `BenchMeshUpBall` | < 0.0001 m | 136 → 136 | (45, 3.4999, 30) both |
| `BenchMeshUpBallTwo` | 8.31 m | 4345 → 4702 | (63.117, 0.4997, 28.944) → (70.933, 0.4997, 26.127) |
| `BenchPushedBox` | 2.07 m | 735 → 814 | (70.899, 0.5, −85.183) → (72.150, 0.5, −86.830) |
| `BenchRidgeBall` | 0.107 m | never → never | (−94.541, 0.4997, −3.292) → (−94.569, 0.4997, −3.289), 0.058 m/s both |
| `BenchRidgeSlowBall` | 0.072 m | 659 → 659 | x −99.497 → −99.495 |
| `BenchSlopeBall` | 0.0062 m | 494 → 494 | x −33.550 → −33.556 |
| `BenchWalkMeshRamp` | 0.026 m | never → never | x 84.906 → 84.880, walking at 1.0002 m/s both |
| `BenchWalkPush` | 0.182 m | never → never | z −86.076 → −85.921 |

`BenchMeshBall` and `BenchMeshUpBallTwo` are pushed along z 30 by the walker of `BenchWalkMeshRamp`, which meets
them (its first difference is at cycle 2882, x 42, one cycle's hiccup moved by one cycle); `BenchPushedBox` is pushed
by the walker of `BenchWalkPush`; `BenchHitBox` is struck by `BenchBulletAtBox`.

### The city replay

`Replay of 'replay-1797599720.json': the same physics digests on all 983 common cycles.` The replay written by that
launch (1447 digests, 36 617 B, sha256 `13f74ecc…550f`) is the same file, to the byte, as the one written on the tree
of run `2026-12-18-multi-internal-edges-three-os`: the city holds no round body in contact (its car is a box with
cast wheels). 0 `VUID-`, the validation layer loaded, exit 0.

## Observations

1. **The sink is gone at every speed**, and with it the end-of-cycle vertical velocity: the ball reads its height at
   rest (0.49972 m) at 5, 10, 20 and 40 m/s. Rolling up the ridge's slope it now rises at exactly v × sin 5°.
2. **A box's numbers are untouched**: the 36 stations without a round body are identical to the bit — the core of a
   side that is not round is its contact point, the same floats as its anchor.
3. **The rolling balls roll further** (`BenchGrooveBallA`, the balls the walker pushes): a ball riding inside the
   ground lost speed to it; a free roll loses nothing now.
4. **After the launch, the ball runs 0.55 % faster than it was launched, at every speed** (40 → 40.219 m/s, its spin
   80 → 78.88 rad/s): its angular momentum about the contact is kept (0.5 × 40 + 0.1 × 80 = 28.0; 0.5 × 40.219 + 0.1 ×
   78.88 = 27.997, per kg), and the solver's rolling radius is 40.219 / 78.88 = 0.5099 m, not 0.4997 m. The contact
   point is halfway between the ground and the ball INFLATED by the speculative margin (0.02 m): 1.01 cm under the
   ground. Older than this change (before it, the sinking ball's rolling radius was 39.90 / 80.5 = 0.4957 m: 0.4713 +
   0.0244). New engine item `speculative-margin-lowers-the-contact-point`.
5. **`BenchGroundRoll` no longer sleeps after the wall**: at cycle 2264 the wall stops it (it climbs the wall 10 cm on
   its spin, as before) and from cycle 2280 it rolls BACK at 0.0356 m/s, its spin matching (0.071 rad/s), gaining
   4 % of that speed over the next 3000 cycles (−0.0371 m/s at cycle 5459). Before, it landed with a forward spin
   (−0.958 rad/s) that brought it back to the wall, and slept at cycle 2311. With no drag and no rolling resistance
   nothing slows a pure roll, and the engine's sleep test (linear speed under 0.05 m/s AND angular speed under
   0.05 rad/s, whatever the size) never passes at 0.071 rad/s. Box2D's test (speed + largest extent × angular speed
   under 0.05 m/s: 0.0356 + 0.5 × 0.071 = 0.071) would not pass either.
6. **One hop left at 10 m/s** at a cell diagonal (cycle 145): the residue of the internal-edge work, 0.0099 m/s, one
   crossing of 380.

## References

- Item `rolling-ball-rides-lower-with-its-spin`; new item `speculative-margin-lowers-the-contact-point`.
- `docs/subsystems/physics/22-round-core-separation.md` (the mechanism, the parity), `02-physics-specific-rules.md`
  rule 4.
- Runs `2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin` (the defect measured, the probe),
  `2026-12-18-multi-internal-edges-three-os` (the bench BEFORE, and the replay's reference).
