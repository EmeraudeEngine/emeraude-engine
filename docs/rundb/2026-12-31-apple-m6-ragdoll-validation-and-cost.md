---
id: 2026-12-31-apple-m6-ragdoll-validation-and-cost
title: "Ragdolls on macOS: the same bodies as on Linux, and what a character costs"
date: 2026-12-31
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (Debug built only)
heads:
  projet-alpha: main@8c64dd82
  emeraude-engine: develop@ee59deab
  emeraude-base: develop@1fd32bbb
  projet-alpha.data: main@7838898
idle: not recorded (see Results, Cost)
supersedes: []
tags: [physics, ragdoll, determinism, cost]
---

# Ragdolls on macOS: the same bodies as on Linux, and what a character costs

## Goal

Does a character left to the physics fall on the Apple M6 as it does on Linux, to the bit where no clip is drawn, and what does it cost there?

## Setup

- Apple clang 21.0.0 (clang-2100.5.3.3), arm64. Release and Debug: 0 error, 0 warning.
- The protocol of `2026-12-31-rtx-3070-ti-ragdoll-the-same-at-every-launch.md`: the same scenes, the same digest of a character (SHA-256 of the place and two axes of each part, 12 digits).
- Cost: a probe in `Scene`, built apart and withdrawn after, that sums the time of the logic with the physics step ("logic") and of the poses ("poses") by number of awake characters. Three launches of each
  scene, alternated, one at a time, no layer.

## Results

`AnimationRagdoll` (31) and `MathSpace3DContacts` (67): 98 passed. Physics bench, one run: 73 stations, digest `786e8dba196039846793e50feec0893dd077151969b2bb4546992323643506fe`, the Linux one.

Every scene: exit 0, 0 `VUID-`, 0 `[Error]`, the layer inserted, all the bodies asleep before the scene starts again.

| Scene | Digests | Against Linux | Asleep after | Joints more than 5° beyond (character, part, degrees) |
|---|---|---|---|---|
| `blast`, turns 1 and 2 | `235b88c7e490`, `332f04c0da76`, `12c1f55b9c81` | the same | 5.6, 5.7 s | (0, 11, 7.1) |
| `player`, turn 1 | `e491ccc0b8ba` | the same | 1.6 s | none |
| `player`, turn 2 | `591ea4b233e5`, `b9f18cb6e17a` | the same | 4.5 s | none |
| `heap`, 8 characters, 144 bodies | another draw of the clips | not comparable | 12.1 s | (0, 17, 6.7), (2, 14, 6.5) |
| `deaths`, 3 characters, 54 bodies | see below | see below | 4.9, 5.8 s | none, then (2, 17, 46.9) |

`deaths`, ten turns over three launches: each character ends in one of two ways, and two launches of four turns are equal turn by turn.

| Character | One end | The other one |
|---|---|---|
| 0, stair | `e121b6eabedc` | `31ff6c611fbc` |
| 1, running | `10cdab25c0b8` | `93f511800cbc` |
| 2, wall | `c3cb90c03189` (no joint beyond) | `5807ea639649` (part 17, 46.9° beyond), 5 turns of 10 |

Cost, medians in microseconds per logic cycle, launches 1, 2, 3:

| Scene | Awake | Logic | Poses |
|---|---|---|---|
| `heap`, 8 characters | 8 | 2809.17, 2854.08, 2810.42 | 370.75, 370.833, 371.833 |
| | 0 | 305.292, 308.083, 312.084 | 7.833, 7.75, 7.833 |
| `deaths`, 3 characters | 3 | 1003.25, 1013.33, 1006.83 | 141.084, 141.625, 142.459 |
| | 0 | 163.334, 164.042, 163.0 | 4.083, 3.708, 3.959 |

One awake character (awake less asleep, divided by their number): 313.0, 318.2, 312.3 of logic and 45.4, 45.4, 45.5 of poses in `heap`; 280.0, 283.1, 281.3 and 45.7, 46.0, 46.2 in `deaths`.
99th percentile of the logic: 3186, 3126, 3214 with eight awake; 1101, 1110, 1114 with three.

⚠️ The load of the machine was not recorded: the script that read it failed. No build and no other instance ran; just after the series the CPU was 97.6 % idle and 75 % of the memory free. The three launches
agree within 2 %.

## Observations

- Eight characters that fall together take about 2.8 ms of a logic cycle of 16.7 ms on this machine; asleep, eight take 0.3 ms.
- `deaths` is not the same at each turn: the clip of a death by the sword is drawn. The two ends of each character are those of the Windows run of the same day.

## References

- `docs/subsystems/scenes/33-ragdolls.md`; `2026-12-31-rtx-3500-ada-ragdoll-validation-and-cost.md`; item `ragdoll-begins-with-a-limb-through-a-wall`.
