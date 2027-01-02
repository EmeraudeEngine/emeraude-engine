---
id: 2027-01-02-rtx-3070-ti-pushed-bodies
title: "The bodies a character pushes, by cycle, before and after"
date: 2027-01-02
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release (one round under AddressSanitizer)
heads:
  projet-alpha: main@7e1c5fd3 + the row 15 of the bench (after)
  emeraude-engine: develop@35fae7be (before); the same + the change of this run (after)
  emeraude-base: develop@3afa85c (after), develop@d0c95a03 (before; the difference is in the wave factory)
  projet-alpha.data: main@0903c73
idle: false (trajectories by cycle, nothing is read from a clock; another instance of the application was open)
supersedes: []
tags: [physics, character, collision-debug]
---

# The bodies a character pushes, by cycle, before and after

## Goal

Does a pushed crate still hop, does it go at the speed of who pushes it, does a body too heavy stay in its place, and does anything else of the bench change?

## Setup

- `tools/physics-bench.py --launch <Release binary> --runs 1 --duration 30` of the downstream testbed (`collision-debug`, window-less, 60 Hz), then 55 s for the lanes to reach their wall, then 20 s under AddressSanitizer.
- Row 6: `BenchWalkPush` (1 m/s, 300 N, no contact properties set) behind `BenchPushedBox` (10 kg, 1 m, combined friction 0.707). Row 15, new: one walker per lane, seven lanes, a wall across the end.
- The hits reported (`NodeCollision`) were counted with a temporary trace, removed after the run.

## Results

`BenchPushedBox`:

| | Before | After |
|---|---|---|
| Largest tilt (30 s) | 1.49° | 0.02° |
| Rise of the box (30 s) | 1.69 cm | 0 |
| Largest vertical speed (30 s) | 0.458 m/s | 0 |
| Speed of the box, cycles 145 to 700 | 0.107 to 1.626 m/s | 1.000 m/s |
| Speed of the walker, cycles 145 to 700 | 0.393 to 1.000 m/s | 1.000 m/s |
| Drift aside (30 s) | 0.85 m; passed by the walker at cycle 812, after 10 m | 0.1 mm |

Row 15, after:

| Station | Read |
|---|---|
| `BenchPushHeavy`, 100 kg | moved by less than 0.1 mm in 55 s; its walker stands 1 cm behind it |
| `BenchPushSlow`, 40 kg | +0.0095 m/s per cycle ((300 − 277) N / 40 kg); 1 m/s after 104 cycles; stopped by the wall at x −46.001, no motion over the last 4 s, its walker neither |
| `BenchPushRun`, a walker at 4 m/s | 4.000 m/s; turned, and the walker passed it at cycle 352, after 20 m |
| `BenchPushTall` | tilt 0.00°, 1.000 m/s; turned, and the walker passed it at cycle 738, after 9 m |
| `BenchPushTip` | falls away from the walker, flat at cycle 250; the walker climbs over it |
| `BenchPushFirst`, `BenchPushSecond` | tilt under 0.03°, 1 m/s |
| `BenchPushDoor` | the walker stopped one cycle, back at 0.99 m/s seven cycles later |

- Every walker that reached the wall: no motion over the last 4 s of 55.
- 81 stations of the 83 of before are identical to the bit over 1800 cycles; the two others are the pair of row 6. `BenchFlatPlate` differs by less than 0.05 mm on its samples of cycles 60 to 62 from one launch to another, before the change as after it.
- Digest of the 30 s, two launches: `df184d02c4fdefc87fb3caab9a7287cfdf34dba56c278982626a6f8e1e0e64fb` (98 stations). Without row 15 and the pair of row 6 (81 stations):
  `ee658643608ceeba3ae8781237142f45b8fd24f1f9f8319e8ce808b087ea1049`, before as after.
- `ragdoll-debug` and `city`, window-less, validation layer loaded: 0 `VUID-`, 0 `[Error]`.
- Hits reported in 30 s: one per arrival (one for the 100 kg, in 30 s of leaning on it; two for the bodies the walker caught up again).
- Head on (a temporary case: the wardrobe of `BenchPushTall` thrown at 4 m/s at its walker): one report, of the contact (3.79 m/s), none of the push at that hit.
- AddressSanitizer and UndefinedBehaviorSanitizer: 0 report, 0 `[Error]`, the trajectories of the Release build.

Three other ways, measured on the way and given up:

| The push | Read |
|---|---|
| One impulse per step, the solver still meeting the character with the velocity of its walk | the solver pushes again, without limit: 100 kg carried 0.65 m, the wardrobe falls, a body leaves at 1.5 times the walk |
| One impulse per step, the walk left out of the contact | 100 kg creeps 2.7 cm in 30 s, 7.5 cm in 55 s; 10 kg goes at 0.88 m/s |
| The same impulse spread over the sub-steps | 100 kg does not move; 10 kg still goes at 0.88 m/s |

## Observations

- A bounded push is a constraint, not an impulse: only solved with the friction does it both hold the heavy body still and bring the light one to the speed asked.
- A body pushed from behind along a straight line is in an unstable balance: after 9 to 20 m on this bench it turns and the walker passes it. Read the speeds while they touch.

## References

- `docs/subsystems/physics/17-kinematic-character.md` § Pushing a body; the bench: the downstream testbed's document of `collision-debug`, row 15.
- `2026-12-18-rtx-3070-ti-internal-edges-bench-before-after`: where the hop was found.
