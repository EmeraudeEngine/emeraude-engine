---
id: 2026-12-31-rtx-3500-ada-ragdoll-validation-and-cost
title: "Ragdolls on Windows: the same bodies as on Linux, and what a character costs"
date: 2026-12-31
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 26H2"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release (Debug built only)
heads:
  projet-alpha: main@8c64dd82
  emeraude-engine: develop@ee59deab
  emeraude-base: develop@1fd32bbb
  projet-alpha.data: main@7838898
idle: true
supersedes: []
tags: [physics, ragdoll, determinism, cost]
---

# Ragdolls on Windows: the same bodies as on Linux, and what a character costs

## Goal

Does a character left to the physics fall with MSVC as it does on Linux, to the bit where no clip is drawn, and what does it cost on a laptop?

## Setup

- MSVC 19.44.35230.0. Release and Debug: 0 error, 0 warning, once `src/Animations/SkeletonDescriptionResource.cpp` no longer took a pointer from `std::ranges::find_if()` on a `std::array` (engine `6cbbe3dd`;
  first C3535).
- The protocol of `2026-12-31-rtx-3070-ti-ragdoll-the-same-at-every-launch.md`: the same scenes, the same digest of a character (SHA-256 of the place and two axes of each part, 12 digits).
- Cost: a probe in `Scene`, built in a separate copy, that sums the time of the logic with the physics step ("logic") and of the poses ("poses") by number of awake characters. Three launches of each scene,
  one at a time, on mains, no build and no other instance, the CPU at 1 to 12 % before each launch, no layer.

## Results

`*Ragdoll*` and `*MathSpace3DContacts*`: 98 passed. Physics bench, 30 s, one launch: 73 stations, digest `786e8dba196039846793e50feec0893dd077151969b2bb4546992323643506fe`, the Linux one.

Every scene: exit 0, 0 `VUID-`, 0 `[Error]`, the layer inserted, all the bodies asleep before the scene starts again.

| Scene | Digests | Against Linux | Asleep after | Joints more than 5° beyond (character, part, degrees) |
|---|---|---|---|---|
| `blast`, turns 1 and 2 | `235b88c7e490`, `332f04c0da76`, `12c1f55b9c81` | the same | 5.8 s | (0, 11, 7.1) |
| `player`, turn 1 | `e491ccc0b8ba` | the same | 1.4 s | none |
| `player`, turn 2 | `591ea4b233e5`, `b9f18cb6e17a` | the same | 4.9 s | none |
| `heap`, 8 characters, 144 bodies, one turn | another draw of the clips | not comparable | 9.7 s | (1, 11, 45.6), (4, 14, 16.0) |
| `deaths`, 3 characters, 54 bodies | see below | see below | 4.3 to 6.0 s | none, but (2, 17, 46.9) at turn 4 |

`deaths`, two launches of four turns, equal turn by turn:

| Turn | 0, stair | 1, running | 2, wall |
|---|---|---|---|
| 1 | `31ff6c611fbc` | `10cdab25c0b8` | `c3cb90c03189` |
| 2 | `e121b6eabedc` | `10cdab25c0b8` | `c3cb90c03189` |
| 3 | `e121b6eabedc` | `93f511800cbc` | `c3cb90c03189` |
| 4 | `e121b6eabedc` | `10cdab25c0b8` | `5807ea639649` |

Cost, medians in microseconds per logic cycle, launches 1, 2, 3:

| Scene | Awake | Logic | Poses |
|---|---|---|---|
| `heap`, 8 characters | 8 | 1101.1, 1106.9, 1161.8 | 180.7, 181.2, 183.9 |
| | 0 | 169.0, 173.5, 163.8 | 4.9, 5.0, 5.0 |
| | none fallen yet | 57.8, 61.1, 61.8 | 110 to 127 |
| `deaths`, 3 characters | 3 | 421.5, 430.2, 435.5 | 71.3, 73.9, 72.9 |
| | 0 | 89.0, 99.0, 92.2 | 2.5, 2.7, 2.7 |
| | none fallen yet | 75.0, 78.6, 81.2 | 285 to 297 |

One awake character (awake less asleep, divided by their number): 116.5, 116.7, 124.8 of logic and 22.0, 22.0, 22.4 of poses in `heap`; 110.8, 110.4, 114.4 and 22.9, 23.7, 23.4 in `deaths`.
Logic with eight awake: 99th percentile 1576.9, 2127.4, 1525.9; maximum 2160.1, 3714.3, 1754.5.

## Observations

- Eight characters that fall together take about 1.1 ms of a logic cycle of 16.7 ms; asleep, eight take 0.1 ms more than none.
- A character that fell costs less in poses than one that stands: the bodies give its pose, no clip is evaluated.
- `deaths` is not the same at each turn: the clip of a death by the sword is drawn. The two ends of each character are those of the macOS run of the same day.
- ⚠️ In `heap`, a joint of one character came to rest 45.6° beyond its limit, where the Linux heap had 8.0° at most. No picture of it was taken.

## References

- `docs/subsystems/scenes/33-ragdolls.md`; `2026-12-31-apple-m6-ragdoll-validation-and-cost.md`; item `ragdoll-begins-with-a-limb-through-a-wall`.
