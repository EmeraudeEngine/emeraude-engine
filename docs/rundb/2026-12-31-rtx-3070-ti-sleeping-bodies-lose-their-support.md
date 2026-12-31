---
id: 2026-12-31-rtx-3070-ti-sleeping-bodies-lose-their-support
title: Bodies asleep on something that goes away wake up and fall
date: 2026-12-31
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@8c64dd82 + the row 14 of its bench
  emeraude-engine: develop@ee59deab + the change of this run, then develop@cc55d477 + the same
  emeraude-base: develop@1fd32bbb
  projet-alpha.data: main@7838898
idle: false (builds and other instances ran beside; every value is read by physics cycle, no duration is measured)
supersedes: []
tags: [physics, sleep, determinism]
---

# Bodies asleep on something that goes away wake up and fall

## Goal

Does a sleeping body fall when what holds it goes away, whatever the way it goes, and does nothing else change?

## Setup

- The physics bench of the downstream testbed with its new row 14 (`tools/physics-bench.py --launch <binary> --duration 30 --runs 1`): ten bodies asleep, their supports go away at the cycle 480 of the scene.
- "Before": the same sources with two sites neutralised, the waking around the places left and the second filing test of the static entities.
- Digest: SHA-256 of `json.dumps(series, sort_keys=True, separators=(',', ':'))`.
- The others: `ragdoll-debug` and `collision-debug`, `--window-less`, validation layer inserted.

## Results

Height of the centre (m), before and after; the cycles where the sleep of the body changes, after.

| Station | At 7.9 s | Before, at the end | After, at the end | Wakes, sleeps |
|---|---|---|---|---|
| `BenchPileMiddle` | 1.498 | 1.498, asleep | 0.499 | 480, 561 |
| `BenchPileTop` | 2.498 | 2.498, asleep | 1.499 | 480, 561 |
| `BenchOffShelf` | 2.000 | 2.000, asleep | 0.500 | 480, 548 |
| `BenchBesideShelf` (witness) | 0.500 | 0.500, asleep | 0.500 | never |
| `BenchOffGhost` | 2.000 | 2.000, asleep | 0.500 | 480, 548 |
| `BenchOffMoved` | 2.000 | 2.000 until 10 s, then 0.499: through its shelf at its new place | 0.500, then 2.000 on the shelf | 480, 548, 600, 698 |
| `BenchHitByHand` | x 60.000 | x 60.000, the block inside it | x 60.099 | 480, 519 |
| `BenchOffLift` | 2.000 | 2.000, asleep | 1.000, on the platform | 480, 578 |
| `BenchOffTilt` | 2.000 | 2.000, asleep | 0.500, at x 73.6 | 480, 605 |
| `BenchCarOffBridge` | 1.821 | 1.821, asleep | 0.823 | 480, 589 |

| Digest of 30 s | |
|---|---|
| The 73 stations of before, two launches | `786e8dba196039846793e50feec0893dd077151969b2bb4546992323643506fe`, the one of the three systems |
| The 83 stations, two launches | `09703ce5ce80eef5c849632dfa96c5da0407d6aab77a2a72563b88ce7839b074` |

- `destroyNode()` on the lowest box of `BenchStack`, five boxes asleep: the four others wake at once and sleep again 3 s later at 0.499, 1.497, 2.496 and 3.495 m. Before: 1.497 to 4.493 m, asleep.
- `ragdoll-debug`, first turn of `deaths`, `blast`, `player` and `heap`: the fifteen digests of `2026-12-31-rtx-3070-ti-ragdoll-the-same-at-every-launch.md`.
- Frozen characters, `heap` with `Core/Physics/MaxRagdolls` 4: four of the eight are frozen 11.8 s after the scene is loaded, the 72 bodies of the four others, which lie on them, stay where they are, asleep.
  Then the four frozen ones are removed: the 72 wake, 64 go down by more than 1 cm, all sleep again within 3 s.
- `setGround()` under 14 sleeping bodies: all wake; 13 sleep again in their place, the last one has no ground any more (item `console-ground-covers-a-quarter-of-the-scene`).
- `physics-joint-debug`, `game-logic`, `city cells-per-side=8`, `constraint-debug`, 15 to 28 s each: as below.

Every launch: exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- ⚠️ A first version never emptied the list of the places: every body fell as in the table, then woke up again every 30 cycles for ever. The heights said nothing, the cycles of the sleep did.
- The bench, the first turn of `deaths`, `blast` and `heap`, `city` and `physics-joint-debug` were run again on the second head: the same digests, 0 `VUID-`, 0 `[Error]`.
- Not measured: the cost. Nothing is done as long as nothing leaves but the comparison of four vectors for each static entity the logic visits and two searches for each character of the step.
- Not run: a change of scale alone, a character that leaves, Debug, macOS, Windows, AMD.

## References

- `docs/subsystems/physics/02-physics-specific-rules.md` § The places solids leave; `docs/caution-points.md` § *bodies asleep on something that went away stayed up in the air*.
