---
id: 2026-12-31-rtx-3070-ti-ragdoll-the-same-at-every-launch
title: Ragdolls: the same bodies at every launch, and the values the other systems are compared with
date: 2026-12-31
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@13fd5edf + the two fixes of this run
  emeraude-engine: develop@e4a4d426
  emeraude-base: develop@d9c5f09
  projet-alpha.data: main@7838898
idle: false (other builds ran beside; every value is read from bodies asleep, but the seconds)
supersedes: [2026-12-31-rtx-3070-ti-ragdoll]
tags: [physics, ragdoll, determinism]
---

# Ragdolls: the same bodies at every launch, and the values the other systems are compared with

## Goal

Does `ragdoll-debug` give the same bodies at every launch, so that another system can be compared with this one? It corrects two statements of the run it names: "the physics is deterministic" held for the
physics, not for the scene, and "at most 1.3° beyond a limit" against a wall held for the clips drawn that day. Its table of the thirty heaps stands.

## Setup

- The downstream testbed, `--window-less --disable-cef --set-vk-layers=VK_LAYER_KHRONOS_validation`, own configuration, caches (empty at each launch) and ports, up to six instances side by side.
- The six launches before the fix and the twelve after it: the same lot, before it was put on the heads above. The table: both, with the same digests.
- `ragdoll-debug scene=deaths | blast | heap | player`. Once all the bodies sleep: their place and two axes (`getNodePhysics()`), their joints (`getPhysicsJoints()`).
- Digest of a character: SHA-256 of `json.dumps([[worldPosition, worldUpward, worldBackward] of each part, in order], separators=(',', ':'))`, its first 12 digits.

## Results

Before the actors were run in their creation order: `blast`, six launches recorded cycle by cycle (420 cycles): five identical to the bit, the sixth different from the first cycle of the bodies on, up to
1.27 m at the end.

After: `blast`, twelve launches, one digest of the 53 bodies. Then, with the scene that waits for its models:

| Scene, turn | Character | Bodies | Digest | First body at |
|---|---|---|---|---|
| `deaths`, 1 and 2 | stair | 18 | `e121b6eabedc` | -2.168, 1.408, -1.364 |
| | running | 18 | `10cdab25c0b8` | -0.065, 0.171, -1.309 |
| | wall | 18 | `5807ea639649` | 2.171, 0.376, -0.595 |
| `blast`, 1 and 2 | paladin | 18 | `235b88c7e490` | -4.575, 0.231, -1.165 |
| | revenant | 16 | `332f04c0da76` | 4.839, 0.168, -2.415 |
| | fox | 19 | `12c1f55b9c81` | 2.971, 0.145, -3.886 |
| `player`, 1 (sword) | head | 1 | `e491ccc0b8ba` | 0.747, 0.090, 3.088 |
| `player`, 2 (explosion) | head | 1 | `591ea4b233e5` | 2.579, 0.120, 5.789 |
| | paladin | 18 | `b9f18cb6e17a` | 3.569, 0.200, -1.525 |
| `heap`, 1 | the eight | 144 | `e6d8673de5c1`, `55baae127dca`, `f3a502039e68`, `26b803f60dca`, `22b17ef4e3ee`, `f8c3e50c7bb9`, `5ae58d60d4ca`, `9d52ad644f86` | |

Two launches at least of each. Asleep 4.3 s after the first body in `deaths`, 5.7 to 5.9 s in `blast`, 1.5 and 4.5 s in `player`, 13.4 and 14.5 s in `heap`.

Joints more than 5° beyond a limit, at rest: `deaths` 1 of 51, 46.9°, the foot the clip had put through the wall; `blast` 1 of 50, 7.1°, the sword in the paladin's hand; `player` 0 of 17; `heap` 1 of 136, 8.0°, a foot.
In `deaths`, five turns of one launch: the foot is caught in the first three, no joint is beyond in the two others.

`game-logic`, `city` (`cells-per-side=8 revenants=4`) and `citadel`, 25 to 28 s each, with the actors in their creation order: as below.

Every launch: exit 0, 0 `VUID-`, 0 `[Error]`, the layer loaded.

## Observations

- ⚠️ With an empty cache and five instances beside, the former scene struck its characters before their models were there: `[Error] … cannot be left to fall`, one for each. It waits for them now.
- The clip of a death by the sword is drawn with the C library's `rand()`: on another system `deaths` and `heap` are other deaths, their digests are not to be compared. No clip is drawn in `blast` and `player`.
- Not measured here: what a ragdoll costs (a probe is ready, the machine was not idle).

## References

- `docs/subsystems/scenes/33-ragdolls.md`; item `ragdoll-begins-with-a-limb-through-a-wall`.
