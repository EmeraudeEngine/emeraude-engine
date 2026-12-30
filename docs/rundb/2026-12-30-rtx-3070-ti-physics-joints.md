---
id: 2026-12-30-rtx-3070-ti-physics-joints
title: Physics joints: how exact, how far a chain stretches, what breaks, what is refused
date: 2026-12-30
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@a40c0549 (local commit) + the working tree of the lot
  emeraude-engine: develop@5657b8a2 (local commit) + the working tree of the lot
  emeraude-base: develop@c5064f5 (local commit) + the working tree of the lot
idle: false (builds and other sessions ran beside; every value is read per physics cycle, none is a duration)
supersedes: []
tags: [physics, joints]
---

# Physics joints: how exact, how far a chain stretches, what breaks, what is refused

## Goal

Does each joint give the answer that is computed for it, hold what it promises in a scene, wake up and let go what it should, and leave the bodies without a joint as they were?

## Setup

- The downstream testbed, `--window-less --disable-cef --set-vk-layers=VK_LAYER_KHRONOS_validation`, own configuration, caches and ports.
- `collision-debug`, `tools/physics-bench.py --duration 30` (cycles 60 to 1859): two launches of the lot, one of the binary of the commits above.
- `physics-joint-debug scene=doors | chains | trailer | lifts`: `recordNodePhysics()` on every node of the first level, 1440 cycles (2000 for the chains); the gaps are computed apart, from the recorded places.
- The refusals, the losses and the breaking: a throwaway build of the first scene that asks for each of them.
- The maths alone: a program that links the header-only joints, no contact.

## Results

Bench, each station against its computed answer:

| Station | Measured | Computed |
|---|---|---|
| Pendulum, 4 m, 20° | period 4.04438 s over 6 periods; swing 1.3681 m in the first quarter, 1.3680 in the last; length 4.00006 to 4.00011 m | 4.0442 s, 1.3681 m, 4 m |
| Chain, 10 links of 1 kg, load of 1 kg at 1 m/s | stretch 8.49 mm at most, 8.49 in the last 10 s | 0 |
| The same, 10 kg | 21.86 mm, 21.74 | 0 |
| The same, 100 kg | 229.24 mm, 149.63 | 0 |
| Door with a limit | 45.000°, asleep | 45° |
| Arm held by its motor | 0.002° of sag | 0 |
| Arm with too weak a motor | falls | falls |
| Bar with a motor | 2.0000 rad/s | 2 |
| Plate on a spring | 1.75207 m | 1.7516 |
| Lift | 1.99914 m, asleep there | 2 |
| Box under its breaking load, box above | 2.9999 m; on the ground | 3; on the ground |
| The 61 stations without a joint, before / after | 0 differing sample of 61 x 1800 | 0 |

Scenes:

| Question | Measured |
|---|---|
| Hinges of the doors, gap | 0.65 mm at most, a ball of 4 kg striking them |
| Door with friction, with a spring, with a motor | 0 to 90°; -7.9 to 40.6°, crosses its frame every 62.5 cycles; 85.9° |
| Lamp of 1.5 kg on 8 links of 0.15 kg, struck | widest gap 6.0 mm, 16 mm longer at the end |
| Ball of 10 kg on 10 links of 0.5 kg, let go from 40° against three boxes of 2 kg (2000 cycles) | widest gap 6.4 mm, 56 mm longer at most; its energy never grows between two turns, from 133 to 115 J; the four turns the same |
| Chain under a trolley the scene moves | widest gap 2.5 mm; first link 0.25 mm from the trolley at 0.93 m/s. **15.8 mm ahead of it before the fix**, one cycle of its motion |
| Hitch of the trailer, 4.6 to 4.8 m/s, bumps included | 0.94 mm at most, 0.27 mm on average; 24.6° of angle at most |
| Lift with its crate | 0.0° of tilt, 0.1 to 1.6991 m |

Asked for on purpose:

| Question | Answer |
|---|---|
| Null joint, itself, point not finite, null axis, breaking load under 0, limits the wrong way round, motor not finite, cone of 200°, nothing the physics moves (x 3), root node, child to parent, parent to child, ninth joint | 15 refused of 15, one error each, nothing changed |
| A static entity removed, a node removed, the owner of a joint removed | the other one wakes up and falls, the joint is gone |
| A joint above its breaking load of 100 N | told once, by its name, already gone; the handler hangs it again: it holds |
| Two that give way in the same step, the handler of the first hangs both again under the same names | told once, both new ones hold |
| A motor set on a body asleep | wakes it: 171.9° in 180 cycles for 57.3° a second |

Every launch: exit 0, 0 `VUID-`, the validation layer loaded; `[Error]`: 0, except the refusals asked for.

## Observations

- **A support had already moved when the step began**: the solver took it from its arrival, and what hung from it ran one cycle ahead. It is taken from its previous place since.
- A chain with a load a hundred times heavier than a link stretches by a tenth of its length: a limit of the method, not of a setting (90 Hz instead of 60 makes it blow up).
- `BenchFlatPlate` differed at cycle 60 between two launches, of the binary of before as well: it falls once its mesh is loaded.
- The cost of a joint was not measured: the machine was in use.

## References

- Physics doc 24, base source-tree doc 53, testbed builtin docs 30 and 32.
