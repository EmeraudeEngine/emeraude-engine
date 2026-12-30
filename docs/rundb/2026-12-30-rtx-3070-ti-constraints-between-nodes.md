---
id: 2026-12-30-rtx-3070-ti-constraints-between-nodes
title: Constraints between nodes: how exact, within what limits, what is refused
date: 2026-12-30
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@784914e0 + the working tree of the lot
  emeraude-engine: develop@f1b5d01e + the working tree of the lot
  emeraude-base: develop@c6f24ab + the working tree of the lot
idle: false (builds and an instance of another session ran beside; every value is read per logic cycle, none is a duration)
supersedes: []
tags: [scenes, animation, constraints]
---

# Constraints between nodes: how exact, within what limits, what is refused

## Goal

Do the constraints give the place they promise at every cycle, stop at their limits, refuse what has no answer, and leave what followed a joint before as it was?

## Setup

- The downstream testbed, `constraint-debug link=turrets | hand-to-hand | camera | gears`, `--window-less --disable-cef --set-vk-layers=VK_LAYER_KHRONOS_validation`, own
  configuration, caches and ports.
- `recordNodePhysics()`: 2450 cycles for the turrets (a whole period of the ball), 1200 for the others. It reads the nodes of the first level alone: for this run, three nodes followed
  the two barrels and the ball.
- The laws are computed apart, from the recorded places of the targets.
- The refusals: a throwaway build of the scene that asks for each of them.
- Before and after: the binary of the commits above against the one of the lot, `animation-debug model=held-objects` and `model=hands`, the same cycles.

## Results

| Question | Measured |
|---|---|
| Turret without limits, from its target | 0.0000° at most over 2450 cycles, a whole turn round it included |
| Turret with limits (70° each side, -10 to 40° up, 50° a second) | -70.00 to 70.00°, 50.00° a second at most; 0.00° from its target in the 2053 cycles where this one is within its range |
| Camera, lag of 0.15 s, against `p += (goal - p) * (1 - exp(-dt / 0.15))` | 0.0015 mm at most over 1200 cycles; aim 0.0000° off, horizon 0.00000° off |
| Gears of 24, 12, 18 teeth over 1200 cycles | 599.500, -1199.000, 799.333°: ratios -2.00000 and 1.33333 |
| Steering wheel, two turns to each side, ratio 0.125, 35° at most | wheels -35.00 to 35.00° |
| Sword from a hand to the other, during the pass | moves by 9.02 mm and 0.76° at most, 0.53 mm at most in one cycle |
| What followed a joint, before and after the lot | the same to the bit over 900 to 1300 cycles: the cube two characters drop and take again, two swords, a rifle, a lever |
| The eight objects a file (glTF, FBX) hangs from a bone, against Blender | within 0.5 mm, scales kept, as before |
| Loops: through a target, a child of a target, two targets, itself, its own child | 5 refused of 5, the chain named: `the place of 'e' depends on its own ('e' -> 'a' -> 'd')` |
| Root node, null, no target, no name, dead target, offset not finite, negative lag, range out of order, unknown axis, fifth constraint | refused, one error each, nothing changed |
| Weight of 2, of 1.25 from the console, a time under 0, a target that does not exist, an unknown constraint | refused, nothing changed |

Every launch: exit 0, 0 `VUID-`; `[Error]`: 0, except the refusals asked for.

## Observations

- The sword goes to the back as well (the hand over the shoulder, both places at the same point during the pass): checked by eye from three sides, not measured.
- One launch of the binary of BEFORE gave the rifle 1.45 mm and the lever 1.2° away from every other launch, of both binaries: the phase of a clip against the scene cycle, on a loaded machine.
  A comparison to the bit takes two launches of each side.
- A time under 0 was taken as "at once" on the first run; it is refused since.

## References

- Scenes doc 32, base source-tree doc 52.
