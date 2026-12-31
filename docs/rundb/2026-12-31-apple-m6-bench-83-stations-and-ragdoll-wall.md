---
id: 2026-12-31-apple-m6-bench-83-stations-and-ragdoll-wall
title: "The 83 stations of the physics bench and the ragdolls against a wall, on macOS"
date: 2026-12-31
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (one launch in Debug, functional only)
heads:
  projet-alpha: main@4ae6443df61545c9e23ae3a9605950495ffeaa77
  emeraude-engine: develop@e0e21e2cf346dd42065fc10a64e7d6c773586ad0
  emeraude-base: develop@a75349e50ecdc8d80fa9305ee0dda0f506c1996b
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: true (no build, no other instance; load average 1.09 before the bench, 1.35 before the last series)
supersedes: []
tags: [physics, ragdoll, macos]
---

# The 83 stations of the physics bench and the ragdolls against a wall, on macOS

## Goal

Do the bodies that lose their support, and the dead killed against a wall, do on macOS what they do on Linux (runs `2026-12-31-rtx-3070-ti-sleeping-bodies-lose-their-support` and `2026-12-31-rtx-3070-ti-ragdoll-against-a-wall`)?

## Setup

- Release and Debug reconfigured and built: 0 error, 0 warning.
- `tools/physics-bench.py --duration 30 --runs 2`.
- `ragdoll-debug`, window-less, validation layer inserted: `wall` and `deaths` start again after 12 s; places and axes of the bodies once asleep, their joints.

## Results

- Bench, both runs: 83 stations `09703ce5ce80eef5c849632dfa96c5da0407d6aab77a2a72563b88ce7839b074`, 73 without row 14 `786e8dba196039846793e50feec0893dd077151969b2bb4546992323643506fe`: those of Linux. No station differs, `BenchFlatPlate` included.
- `wall`, six turns in one launch: 8 characters asleep 6.8 to 7.1 s after the first body, 132 joints read of 132 at each turn, none more than 5° beyond a limit, no middle past the front of the wall.

| Turn | Digests of the characters 0 to 7 |
|---|---|
| 1 | `14e8ee47a6ca` `b328466700b0` `338f4c2ef765` `b49e553291e7` `2d4a2e019b00` `4192336a91c4` `d99cf559f58c` `3e2070cf4adb` |
| 2 | `dd1e80a156ad` `27f9d54dad58` `a397e5256968` `eacfbe246f7b` `2191a36ac9cc` `239df2adca4d` `055be9f66768` `3976cb273de6` |
| 3 | `14e8ee47a6ca` `27f9d54dad58` `a397e5256968` `b49e553291e7` `2d4a2e019b00` `4192336a91c4` `d99cf559f58c` `3e2070cf4adb` |
| 4 | `14e8ee47a6ca` `27f9d54dad58` `a397e5256968` `c69f71a90cd6` `4880366a2a0a` `dccbf6822ae6` `116e081fddf0` `6a1ea94c4e77` |
| 5 | `dd1e80a156ad` `b328466700b0` `338f4c2ef765` `f7b647f13e53` `e84aed487274` `dccbf6822ae6` `116e081fddf0` `6a1ea94c4e77` |
| 6 | `dd1e80a156ad` `27f9d54dad58` `338f4c2ef765` `c69f71a90cd6` `4880366a2a0a` `662256ca2e20` `db586b2ac2bd` `6a1ea94c4e77` |

- `wall`, Debug, one turn: 132 joints read, nothing beyond, nothing past the wall, exit 0, no assertion.
- `deaths`, three turns: 51 joints read of 51, none beyond. `4350ce11a7d1` for the climber of two turns, `10cdab25c0b8` and `8f17863894d7` in one: those of Linux; the others are other clips.
- `blast`: `235b88c7e490` `332f04c0da76` `12c1f55b9c81`, one joint 7.1° beyond (character 0, part 11): as Linux. `player`: `e491ccc0b8ba`: as Linux.
- Every launch: exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- The death clips are drawn by the C library, so the turns of `wall` are not those of Linux. 40 of the 48 digests above are among those Linux gave at the same place of the wall, turns 2 and 5 whole. The clips were not read here: the 8 others are taken for
  draws not met on Linux, not proven.
- ⚠️ A first series read the joints of all the characters together, at the end of the turn, and took a refused answer for an empty list: with a last body asleep after 10.7 s of a turn of 12 s, 21 to 81 joints of 132 were read, and the line said that none was
  beyond its limit. A check that reads a scene which starts again counts what it read. The series above was read character by character, as soon as each one slept.

## References

- `docs/subsystems/physics/02-physics-specific-rules.md` § The places solids leave, `docs/subsystems/scenes/33-ragdolls.md`.
