---
id: 2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin
title: A rolling ball rides lower as it spins faster — a free-rolling 0.5 m ball at 5, 10, 20 and 40 m/s on flat ground
date: 2026-12-18
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9, GCC 14.2.0"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@98250cec + the uncommitted internal-edge stations + a TEMPORARY probe (two lines of the demo: the launch speed of one station read from the environment), removed after the run and never committed
  emeraude-engine: develop@6fb0810f + the uncommitted internal-edge change (the tree of run 2026-12-18-rtx-3070-ti-internal-edges-bench-before-after, "final")
  emeraude-base: develop@b0da5ee + the uncommitted internal-edge change (the same tree)
idle: true
supersedes: []
tags: [physics, solver, contacts, sphere, rolling, soft-step, bench]
---

# A rolling ball rides lower as it spins faster — a free-rolling 0.5 m ball at 5, 10, 20 and 40 m/s on flat ground

## Goal

Reading the bench of the internal-edge work again: the ball of `BenchGroundRoll`, rolling at 5 m/s on the flat ground,
reads a height of 0.4961 m and a vertical velocity of −0.0817 m/s at the end of EVERY cycle, where the same ball,
stopped, reads 0.4997 m and 0. Two questions:

1. Does that gap grow with the ball's speed, and how much is it at 10, 20 and 40 m/s?
2. Is it the internal-edge change, or was it there before?

## Setup

- The tree of run `2026-12-18-rtx-3070-ti-internal-edges-bench-before-after` ("final"), Release, GCC 14.2.0, plus a
  temporary probe in the downstream testbed's `collision-debug` demo: the launch speed of `BenchGroundRoll` (5 m/s in
  the demo) read from an environment variable, its spin set to speed / radius as the demo does. The probe was removed
  after the four launches (the source back to its bytes, sha256 compared with a copy made before) and the binary
  rebuilt. The probe binary's own sha256 was not recorded; the control below stands for it.
- The station: a 0.5 m, 1 kg ball, no linear drag, no angular drag, friction 0.5, restitution 0, launched ROLLING
  along +X from x −90 at z −20.3 (between two grid lines of the 1 m ground grid), the world box's wall at x +100.
- Four launches (5, 10, 20, 40 m/s), one at a time, window-less, no validation layer, the sound sent to a file, the
  settings neither read back nor written; per launch:
  `python3 tools/physics-bench.py --port 7780 --duration 20 --out run-probe-roll-<speed>.json` — every physics cycle
  from scene cycle 60 to 1259, 60 Hz.
- The machine was idle (load average 0.5 before the first launch). Nothing here is a duration.
- **Control**: the 5 m/s launch is identical, on its 1200 cycles and on the position and the velocity of the station,
  to the final run of the internal-edge run file. The probe changes nothing else.

## Results

Every launch exited with code 0; 0 `VUID-`; one `[Error]` line each, the expected one of the sound-to-a-file mode
(`There is no audio input device on the system!`).

While the ball rolls towards the wall (every cycle up to two cycles before it meets it):

| Launch | Speed read (m/s) | Spin read (rad/s) | Cycles | Height of the centre (m) | Under its height at rest (0.49972 m) | Vertical velocity at the end of a cycle (m/s) |
|---|---|---|---|---|---|---|
| 5 m/s | 5.0224 to 5.0227 | 9.885 to 9.886 | 1200 (never reaches the wall) | 0.49612 to 0.49615 | 3.6 mm | −0.0818 to −0.0805 |
| 10 m/s | 10.0353 to 10.0358 | 19.817 to 19.820 | 1071 | 0.49265 to 0.49283 | 6.9 to 7.1 mm | −0.1102 to −0.0817 |
| 20 m/s | 20.0204 to 20.0210 | 39.893 to 39.896 | 506 | 0.48362 to 0.48372 | 16.0 to 16.1 mm | −0.1229 to −0.1223 |
| 40 m/s | 39.8996 to 39.9022 | 80.487 to 80.499 | 223 | 0.47130 to 0.47152 | 28.2 to 28.4 mm | −0.1501 to −0.1220 |

- The lane is kept: z stays −20.3000 while the ball rolls at 10, 20 and 40 m/s; at 5 m/s it moves by 2.6 mm over
  the 100 m rolled in the recording (−20.3000 to −20.2974).
- The speed and the spin are constant over the roll, to the fourth decimal: nothing brakes the ball. Launched at
  exactly speed = spin × radius (0.5 m), each ball has settled before the recording starts at a speed / spin of
  0.5080 m (5 m/s), 0.5064 m (10 m/s), 0.5018 m (20 m/s) and 0.4957 m (40 m/s).
- The height is constant within 0.2 mm per launch; at 10 m/s it alternates between 0.4927 and 0.4928 from one cycle to
  the next (the vertical velocity between −0.083 and −0.096).
- After the wall (a spinning ball climbs it): the centre goes up to 0.88 m (10 m/s), 2.06 m (20 m/s), 6.97 m
  (40 m/s); at the end of the recording the ball is back on the ground at 0.4997 m, its vertical velocity 0, in the
  three launches that reach the wall (awake still).

Before the internal-edge change (the "before" run of the internal-edge run file, the same stations, grounded and awake
samples sorted by spin):

| Station | Spin (rad/s) | Samples | Under the nominal height (0.5 m): median | Largest | Smallest |
|---|---|---|---|---|---|
| `BenchGroundRoll` | 2.5 to 7.5 | 2296 | 0.54 mm | 2.21 mm | −7.83 mm (lifted by a ghost contact) |
| `BenchGroundRoll` | 7.5 to 12.5 | 69 | 2.21 mm | 2.99 mm | −9.93 mm |
| `BenchMeshBullet` | 12.5 to 17.5 | 13 | 3.38 mm | 4.59 mm | −8.40 mm |

## Observations

- **The gap grows with the spin**: 3.6 mm at 9.9 rad/s, 7 mm at 19.8, 16 mm at 39.9, 28 mm at 80.5 — a ball rolling
  at 40 m/s rides 2.8 cm inside the ground, 5.7 % of its radius. It is a steady state: no bounce, no loss of speed, no
  drift.
- **It was there before the internal-edge change**: the same order at the same spins, in the cycles where no ghost
  contact carried or kicked the ball. That change did not create it; it removed what hid it.
- **The mechanism, read in the code** (`Physics::SoftStepSolver::solveContacts()`): at each of its four sub-steps the
  solver recomputes a contact point's separation from the motion of the step so far, the point's anchor ROTATED with
  its body (`deltaPosition + deltaRotation.rotatedVector(anchor)`). The anchor of a ball on the ground is the point
  under its centre: rotated with the spinning ball it rises by R (1 − cos(ω t)), although a sphere's lowest point does
  not move when the sphere turns. A separation above zero is solved as a speculative contact (the gap may close): from
  that sub-step on, gravity is no longer answered, and the ball settles at the depth where its contact reads as
  separated. Computed rise of the anchor after 1, 2, 3 and 4 sub-steps (R = 0.5 m, sub-step 1/240 s):

  | Spin (rad/s) | 1 | 2 | 3 | 4 | Measured depth under 0.5 m |
  |---|---|---|---|---|---|
  | 9.886 | 0.42 mm | 1.70 mm | 3.81 mm | 6.77 mm | 3.85 to 3.88 mm (the third sub-step's) |
  | 19.82 | 1.70 mm | 6.80 mm | 15.27 mm | 27.03 mm | 7.17 to 7.35 mm (the second's) |
  | 39.89 | 6.89 mm | 27.37 mm | 60.9 mm | 106.5 mm | 16.3 to 16.4 mm (between the first's and the second's) |
  | 80.49 | 27.86 mm | 108.3 mm | 232.4 mm | 386.4 mm | 28.5 to 28.7 mm (the first's) |

  The vertical velocity read at the end of a cycle is the gravity of the sub-steps left unanswered: −0.0817 m/s is two
  sub-steps of gravity (2 × 9.81 / 240), −0.1226 three.
- The recorder is not at fault and neither is the ground: the same ball stopped reads 0.4997 m and 0.
- ⚠️ For anyone reading a bench: "vertical velocity 0" and "height = radius" are not what a ROLLING ball reads. A
  height range and a jump count are the measures.
- Not measured: a ball with an angular drag (the bench's other balls: 0.05) at high speed, a capsule rolling on its
  side, a ball on a slope or on a mesh, Windows and macOS. No other engine was run on this scene, and how Jolt, PhysX
  and Chaos follow a round body's contact between solver iterations was not read.

## References

- Item `rolling-ball-rides-lower-with-its-spin` (the defect, the candidates for a fix).
- Run `2026-12-18-rtx-3070-ti-internal-edges-bench-before-after` (the tree, the "before" run, the station).
- [`../subsystems/physics/21-internal-edges.md`](../subsystems/physics/21-internal-edges.md) § Not proven.
