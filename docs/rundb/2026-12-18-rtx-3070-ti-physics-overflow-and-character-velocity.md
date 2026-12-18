---
id: 2026-12-18-rtx-3070-ti-physics-overflow-and-character-velocity
title: The physics octree's overflow and a character's mirrored velocity — teleports, the bench by cycle, a city drive
date: 2026-12-18
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@863c4289
  emeraude-engine: develop@659baefb + the uncommitted change this run validates (the physics octree's overflow, a character's mirrored velocity, FrameCapture exported)
  emeraude-base: develop@b0da5ee
idle: false
supersedes: []
tags: [physics, octree, boundary, character, velocity, determinism, replay, bench]
---

# The physics octree's overflow and a character's mirrored velocity — teleports, the bench by cycle, a city drive

## Goal

Two defects fixed together, each to prove:
1. a collidable entity put entirely outside the world box left the physics octree and was never stepped again,
   silently — does the overflow keep it a body, bring a moving one back, and say so?
2. a kinematic character's node read a zero velocity while it moved — does it now read the motion achieved, is
   anything integrated twice, and does it read zero once the character is no body any more?
And: does anything ELSE move (the bench by cycle, yesterday's replay file)?

## Setup

- GCC Release, `EMERAUDE_PORTABLE_FLOATING_POINT` On, `--window-less`, no validation layer, the sound to a file, test
  ports 7780 / 17779, settings neither read back nor written. Results are per-cycle states, never timings: the machine
  was not idle (a gate had just run) and it does not matter here.
- Everything below ran on the FINAL binary of the change, except the "before" of the teleports (the same tree with the
  overflow switched off: the re-file's answer ignored, as before the change).
- Teleports: the downstream testbed's `physics-debug` (boundary 500 m). `setNodePosition()` of a 1 m ball to
  (0, 25, 5000), of a barrel to (0, 2000, 0), of the flying player (a kinematic character) to (−3000, 30, 0), all asleep
  or still before. Before: `getNodePhysics()` every 0.5 s for 6 s. After: `recordNodePhysics()` of the three nodes,
  420 consecutive cycles around the teleport.
- Bench: `tools/physics-bench.py --duration 90` on `collision-debug` (53 stations, scene cycles 60 to 5459, every
  cycle recorded), compared by cycle with the bench of the previous change (the tree committed as develop@659baefb,
  run `2026-12-18-rtx-3070-ti-city-replay-determinism`): position, upward and backward vectors, linear and angular
  velocities, sleep flag.
- City: `city` (`cells-per-side=24`, `seed=3`), keys injected: the player walks, steps into the car WHILE walking
  (the walk key still down), drives, steps out, walks, stops; `getNodePhysics()` of the player and of the car.
- Replay: yesterday's reference file (`replay-1797557075.json`, sha256 `a5b4877c…8319`, 983 digests) replayed twice;
  the second time with `recordNodePhysics()` of the 11 root nodes over scene cycles 20 to 1319.

## Results

### Teleports

Before (12 reads, 0.5 s apart):

| Body | Read at every one of the 12 reads | Log |
|---|---|---|
| ball | position (0, 25, 5000), velocity (0, 0, 0), awake, not grounded | 0 line |
| barrel | position (0, 2000, 0), velocity (0, 0, 0), awake, not grounded | 0 line |
| flying character | position (−499.75, 30, 0), velocity (0, 0, 0) — clamped by its own step (2026-10-31) | — |

After (420 cycles, 18241 to 18660, consecutive):

| Body | Cycles recorded outside the box | The cycle of the teleport | Then |
|---|---|---|---|
| ball | 0 | (−0.32, 1.00, −9.45) asleep → (0, 24.9983, 498.9937), v (0, −0.16347, −0.78496) | −0.16345 m/s per cycle; lands, rests at (−0.24, 1.00, 497.55), grounded |
| barrel | 0 | (1.31, 0, −8.36) asleep → (0, 499.1123, 0), v (0, −0.47181, 0) | −0.1634 m/s per cycle; at (0, 322.85, 0), −46.26 m/s at the last cycle |
| flying character | 0 | (0, 0.01, 10) → (−499.75, 30, 0), v (0, 0, 0) | velocity exactly 0 on the 420 cycles |

The log, one line per body (none for the character):

```
[Warning][Scene] The entity 'Sphere0' is entirely outside the scene boundary (Vector3([      0.00000000,      25.00000000,    5000.00000000]), boundary 500.00000000 m): the physics step keeps it and brings a moving body back inside.
[Warning][Scene] The entity 'ACTOR_00000000000000000000000001' is entirely outside the scene boundary (Vector3([      0.00000000,    2000.00000000,       0.00000000]), boundary 500.00000000 m): the physics step keeps it and brings a moving body back inside.
```

One `[Error]` line in every run of this file, expected: `There is no audio input device on the system!`.

### The bench by cycle

| Compared | Identical stations | Differing |
|---|---|---|
| before the change / final | 44 of 53 | 9, in `linearVelocity` ONLY: the 9 kinematic characters |
| first build of the change / final build | 53 of 53 | 0 |

The 9: `BenchWalkFlat`, `BenchWalkSteep`, `BenchWalkRamp`, `BenchWalkStairs`, `BenchWalkMeshStairs`,
`BenchWalkMeshRamp`, `BenchWalkPlatform`, `BenchWalkPush`, `BenchStandSlope`. Their positions, orientations, angular
velocities and sleep flags are identical on the 5400 cycles. Their velocity read (0, 0, 0) on every cycle before;
after:

| Station | Cycles moving | Speed while moving | Otherwise |
|---|---|---|---|
| `BenchWalkFlat` (wants 1 m/s along +X for ever) | 3523 | 0.999985 (x under 64 m) then 1.000214 m/s; the last step 0.5145 | exactly 0 for 1877 cycles, standing against the world box's wall at x = 99.70 |
| `BenchWalkPlatform` (wants 0, carried) | 3240 | 2.13 to 2.27 m/s | exactly 0 for 2160 cycles, while the platform stands still |
| `BenchWalkOnBox` (wants 0) | 0 | — | exactly 0, 5400 cycles |
| `BenchWalkSteep` (a 50° ramp blocks it) | 109 at 0.999999 m/s | — | never 0 after: 2.8 · 10⁻⁷ m/s (median), 16 heights around 0.01 m, x between two values |
| `BenchStandSlope` (wants 0, on a 30° ramp) | 0 | — | never 0: 0.7 to 1.4 · 10⁻⁵ m/s, its height over three values (1.6575706, 1.65757072, 1.65757084) |
| `BenchWalkRamp` | 5400 | 0.999985 to 7.42 m/s | the fall off the ramp's end: vy down to −7.36 m/s |
| `BenchWalkStairs` (0.29 m steps) | 3455 | each step: vy +3.36 m/s for one cycle, then 1.95 → 0 over 21 cycles | exactly 0 for 1944 cycles (against the wall at z = −99.70) |
| `BenchWalkMeshRamp` | 5400 | one cycle at vy +15.78 m/s (cycle 2382: 0.01 → 0.273 m in one step) | — |
| `BenchWalkPush` | 2346 | up to 1.0006 m/s | exactly 0 for 3054 cycles |

### The city drive (the player's node)

| Moment | Node velocity | The controller's own velocity |
|---|---|---|
| standing | (0, 0, 0) | (0, 0, 0) |
| walking | (0.8536, −0.0302, −1.1096), 1.40 m/s | the same |
| 0.1, 0.2, 0.3, 0.4 s after stepping into the car, the walk key down | (0, 0, 0) | (0.8536, −0.0302, −1.1096), unchanged |
| the car driving at 11.9 m/s | (0, 0, 0) | unchanged |
| stepped out | (0, 0, 0) | (0, 0, 0) |
| walking again | (1.39998, −0.0115, 0.0034) | the same |
| stopped | (0, 0, 0) | (0, 0, 0) |

### Yesterday's replay file

`Replay of 'replay-1797557075.json': the physics DIVERGES from scene cycle 0 (983 common cycles).`

| Compared with yesterday's digests | Common cycles | Differing cycles |
|---|---|---|
| final binary, first replay | 1447 | 10: scene cycles 0 to 9 |
| final binary, second replay | 1348 | 10: scene cycles 0 to 9 |
| the two replays of the final binary | 1348 | 0 |

Over scene cycles 20 to 1319 (recorded): none of the five characters has a non-zero velocity, and the digests equal
yesterday's as written.

## Observations

- The overflow brings a body back at the END OF THE CYCLE of the teleport (0 recorded cycle outside): a ball 4500 m
  beyond a wall is put back against it with a small velocity towards the inside (−0.785 m/s here), not thrown.
- The mirror is what the character did: a walker that still wants 1 m/s reads exactly 0 against a wall. Nothing moved
  a character twice (positions identical on 5400 cycles).
- The physics digest hashes the velocity, so a scene's digests change where a character moves: in the city, ten
  cycles — the four revenants are created 0.1 m above the road and fall for 8.6 cycles. From cycle 10 the world is
  the one of yesterday, bit for bit, the whole drive included. ⚠️ The first ten cycles were not decomposed body by
  body: the per-cycle recorder is armed through the console, and the scene was already at its cycle 8 when it
  answered.
  A replay file recorded before this change gives "diverges from cycle 0" on a build that has it: record again.
- Points of attention, all of before the change, now visible in the velocity:
  - a character standing on a slope, or pressed against a ramp too steep for it, has its position rewritten every
    cycle, one ulp away (never at rest: a re-file in the physics octree every cycle);
  - the controller's own velocity keeps its last value while the character is no body (a driver seated while the
    walk key was down reads 1.40 m/s there for the whole drive);
  - a seated driver's node reads 0 while its vehicle moves at 12 m/s: no listener Doppler from the drive;
  - a step-up is done in one cycle: 26 cm read +15.8 m/s.
- One launch of the series ended on an illegal-instruction trap in the embedding application's browser thread (a
  known, unrelated defect of that application's side; the kernel names the thread); it was run again.

## References

- `docs/subsystems/physics/06-critical-ground-and-boundary-conventions.md` § An entity put entirely outside the world
  box, `docs/subsystems/physics/17-kinematic-character.md` § The node's velocity mirrors the motion achieved,
  `docs/subsystems/scenes/28-physics-digest-and-replay.md`.
- The items this closes: `physics-octree-drops-an-entity-outside-the-boundary` (2026-10-31),
  `character-node-velocity` (2026-10-02).
- Runs: `2026-12-18-rtx-3070-ti-city-replay-determinism`, `2026-12-18-multi-city-replay-three-os`.
