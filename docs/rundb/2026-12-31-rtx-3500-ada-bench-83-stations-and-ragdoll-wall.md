---
id: 2026-12-31-rtx-3500-ada-bench-83-stations-and-ragdoll-wall
title: "The 83 stations of the physics bench and the ragdolls against a wall, on Windows"
date: 2026-12-31
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB + Intel UHD"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release, MSVC 19.44.35230 (one launch in Debug, functional only)
heads:
  projet-alpha: main@4ae6443df61545c9e23ae3a9605950495ffeaa77
  emeraude-engine: develop@e0e21e2cf346dd42065fc10a64e7d6c773586ad0
  emeraude-base: develop@a75349e50ecdc8d80fa9305ee0dda0f506c1996b
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: true (no build, no other instance; single CPU readings before the launches 1 to 6 %, and 80 % and 56 % just after an instance had ended)
supersedes: []
tags: [physics, ragdoll, windows]
---

# The 83 stations of the physics bench and the ragdolls against a wall, on Windows

## Goal

Do the bodies that lose their support, and the dead killed against a wall, do on Windows what they do on Linux (runs `2026-12-31-rtx-3070-ti-sleeping-bodies-lose-their-support` and `2026-12-31-rtx-3070-ti-ragdoll-against-a-wall`)? Does the joint
seen 45.6° beyond its limit in a heap (`2026-12-31-rtx-3500-ada-ragdoll-validation-and-cost`) come back, and which one is it?

## Setup

- Release and Debug reconfigured and built: 0 error, 0 warning (`/W4 /WX`).
- `tools/physics-bench.py --duration 30 --runs 2`, with folders of its own and the validation layer.
- `ragdoll-debug`, window-less, validation layer inserted: each character read as soon as its bodies sleep (the heap: once all sleep), the joints read counted.

## Results

- Bench, both runs: 83 stations `09703ce5ce80eef5c849632dfa96c5da0407d6aab77a2a72563b88ce7839b074`, 73 without row 14 `786e8dba196039846793e50feec0893dd077151969b2bb4546992323643506fe`: those of Linux, `BenchFlatPlate` included.
- `wall`, six turns: 8 characters asleep 6.0 to 6.6 s after the first body, 132 joints read of 132, none more than 5° beyond a limit, no middle past the front of the wall.

| Turn | Digests of the characters 0 to 7 |
|---|---|
| 1 | `14e8ee47a6ca` `27f9d54dad58` `338f4c2ef765` `b49e553291e7` `02a09ed6f27e` `3b82c7f0bcee` `3ad8897a9e2d` `5afdd37e2587` |
| 2 | `dd1e80a156ad` `b328466700b0` `a397e5256968` `eacfbe246f7b` `2191a36ac9cc` `239df2adca4d` `db586b2ac2bd` `6a1ea94c4e77` |
| 3 | `14e8ee47a6ca` `b328466700b0` `a397e5256968` `b49e553291e7` `02a09ed6f27e` `dccbf6822ae6` `116e081fddf0` `6a1ea94c4e77` |
| 4 | `dd1e80a156ad` `b328466700b0` `a397e5256968` `f7b647f13e53` `e84aed487274` `662256ca2e20` `055be9f66768` `3976cb273de6` |
| 5 | `14e8ee47a6ca` `b328466700b0` `a397e5256968` `b49e553291e7` `2191a36ac9cc` `239df2adca4d` `055be9f66768` `3976cb273de6` |
| 6 | `14e8ee47a6ca` `27f9d54dad58` `338f4c2ef765` `eacfbe246f7b` `02a09ed6f27e` `058861d22ac8` `db586b2ac2bd` `6a1ea94c4e77` |

- `wall`, Debug, one turn: the eight digests of the first turn of Release, 132 joints read, nothing beyond, nothing past the wall, exit 0, no assertion.
- `deaths`, three turns: 51 joints read of 51, none beyond.
- `blast`: `235b88c7e490` `332f04c0da76` `12c1f55b9c81`, one joint 7.1° beyond (character 0, part 11); `player`: `e491ccc0b8ba`: as Linux.
- `heap`, three turns, 136 joints read of 136 each, 8 joints of 408 more than 5° beyond (character, part, degrees):

| Turn | Beyond | Last one asleep |
|---|---|---|
| 1 | (1, 11, 45.6) (4, 14, 16.0) | 11.2 s |
| 2 | (3, 14, 26.2) (6, 14, 10.4) (7, 14, 7.3) | 13.3 s |
| 3 | (3, 3, 8.7) (4, 11, 60.7) (5, 14, 7.8) | 16.5 s |

- Every launch: exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- The joint 45.6° beyond comes back at the first turn of each launch: it is part 11, the sword in a paladin's hand, as the 60.7° of the third turn and the 7.1° of `blast`. Part 14 is a foot, part 3 the neck. The thirty heaps of Linux had 26 joints of 3944
  beyond 5°, the worst by 59°: three heaps are too few to say that Windows does worse. No picture was taken, and what holds the sword was not looked for.

## References

- `docs/subsystems/scenes/33-ragdolls.md` § Known gaps, `docs/subsystems/physics/02-physics-specific-rules.md` § The places solids leave.
