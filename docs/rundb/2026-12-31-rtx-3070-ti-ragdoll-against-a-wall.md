---
id: 2026-12-31-rtx-3070-ti-ragdoll-against-a-wall
title: "Ragdolls against a wall, with and without the physics that takes over sooner"
date: 2026-12-31
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@8c64dd82 + the bench row published as 235f1bde + the change of this run
  emeraude-engine: develop@29afdc7f + the change of this run
  emeraude-base: develop@1fd32bbb
  projet-alpha.data: main@7838898
idle: false (other builds ran beside; every value is read from places and joints, none from a clock)
supersedes: []
tags: [physics, ragdoll, animation]
---

# Ragdolls against a wall, with and without the physics that takes over sooner

## Goal

Does a character whose death clip is played against a wall keep its limbs on the near side of it, once the clip ends as soon as one is about to enter it?

## Setup

- The downstream testbed, `--window-less --set-vk-layers=VK_LAYER_KHRONOS_validation`, own configuration, caches and ports, up to six instances side by side.
- `ragdoll-debug scene=wall` (new: six paladins and two revenants, 35 to 90 cm from a wall 20 cm thick, their back, face or side to it) and `scene=deaths` (its third paladin, 50 cm from the same wall).
- One binary; "without" is the same one with the look for a wall switched off by a temporary variable, removed since. Which part ended a clip, and when, comes from a temporary trace, removed too.
- "Past the wall": the middle of a body is behind the front face. Read at the first sample of the bodies and once they all sleep (`getNodePhysics()`); "beyond": more than 5° over a limit (`getPhysicsJoints()`).
- Digests: as in `2026-12-31-rtx-3070-ti-ragdoll-the-same-at-every-launch`, on the final binary.

## Results

| | Without | With |
|---|---|---|
| `wall`, four turns: characters read at rest | 26 of 32 (the others still moved, or were not read, when the turn ended) | 32 of 32 |
| ... with a part past the wall at rest | 4 (a paladin's foot, twice; six parts of a revenant's trunk and arms, 12 to 47 cm behind the face, twice) | 0 |
| ... with a joint beyond its limit | 2 (an ankle, 50.7°) | 0 |
| `deaths`, four turns: the paladin at the wall, a foot behind it, the ankle 46.9° beyond | 3 | 0 |

When the clips ended against the wall (their moment is 76 or 172 cycles for a paladin, 48 or 92 for a revenant), first two turns of one launch of `wall`:

| Character | Ended after (cycles) | By |
|---|---|---|
| Back to the wall, 50 cm | 18; 97 | the right arm; a foot, which was in the wall when the clip began and came out first |
| Back to the wall, 35 cm | 96; 16 | the same foot; the right arm |
| Facing it, 50 cm | 1; 0 | the left forearm |
| Facing it, 90 cm | its moment, twice | |
| Its side to it, 50 cm | 45; 7 | the shield |
| Its other side to it, 50 cm | 2; 2 | the right hand |
| A revenant at 45°, 60 cm | 12; 12 | the back |
| A revenant at 135°, 60 cm | 32; 32 | a thigh |

In `deaths`: the paladin at the wall after 97 cycles instead of 172, by the same foot; the one on the stair after 26 instead of 76, when his foot enters the step behind him; the one who runs, at his moment.

The same wall made of triangles instead of a box (temporary): 16 characters of 16 on the near side, no joint beyond its limit.

An explosion created 30 cycles after the blow (temporary): the one character its clip still led was thrown at once, 131 cycles before its moment.

Digests (final binary): `deaths` `4350ce11a7d1` `10cdab25c0b8` `8f17863894d7`. `wall`, with the clips that were drawn (1: `death_1`, 2: `death_2`), five launches of three turns, one result for each draw:

| Clips | Digests |
|---|---|
| 1 2 2 1 2 2 1 2 | `dd1e80a156ad` `27f9d54dad58` `a397e5256968` `b49e553291e7` `2d4a2e019b00` `4192336a91c4` `d99cf559f58c` `6a1ea94c4e77` |
| 2 1 1 1 1 1 1 2 | `14e8ee47a6ca` `b328466700b0` `338f4c2ef765` `f7b647f13e53` `e84aed487274` `dccbf6822ae6` `116e081fddf0` `6a1ea94c4e77` |
| 1 1 2 2 2 2 2 1 | `dd1e80a156ad` `b328466700b0` `a397e5256968` `eacfbe246f7b` `2191a36ac9cc` `239df2adca4d` `055be9f66768` `3976cb273de6` |

⚠️ Neighbours touch each other: the digest of one depends on the clips of those beside him. A launch with empty caches drew other clips, on this same system: the draw follows the C library's `rand()`, and how often it was
called while the models were awaited.

Unchanged to the bit from before the lot: `blast`, `player`, `heap`, the runner of `deaths`, the 83 stations of the physics bench (two launches). On a more loaded machine `BenchFlatPlate` alone differed,
with a binary of before as well: it falls once its mesh is loaded, and fell asleep between cycles 60 and 69, at the same height.

0 `VUID-`, 0 `[Error]` in every launch.

## Observations

- A character 50 cm from a wall and facing it plays nothing of its clip: it collapses where it stands.
- The first version took the margin of the contacts for a depth, and did not see a limb whose middle was past a wall made of triangles: found by asking `Scene::wallDepths()` for solids at known places, not by the scene, whose
  characters all ended on the near side with it too.
- Not measured: the cost of the look for a wall (the machine was not idle). Not run: the other systems, a character killed against a steep relief.

## References

- `docs/subsystems/scenes/33-ragdolls.md` § A wall in the way of the clip; `docs/subsystems/scenes/27-ray-cast-through-the-physics-world.md` § `Scene::wallDepths()`.
