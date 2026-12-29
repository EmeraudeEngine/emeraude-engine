---
id: 2026-12-29-rtx-3070-ti-skeletal-cross-fade
title: How far one joint jumps when a character changes clip, with and without the cross-fade
date: 2026-12-29
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA GeForce RTX 3070 Ti, driver version 620.70.10"
build: Release
heads:
  projet-alpha: main@8a617222 + the working tree of the lot (not committed when measured)
  emeraude-engine: develop@11a1adff + the working tree of the lot
  emeraude-base: develop@0a31def + the working tree of the lot
idle: false (the two sides ran at the same time; a pose per logic cycle does not depend on the load)
supersedes: []
tags: [ab, animation, skeletal, cross-fade]
---

# How far one joint jumps when a character changes clip, with and without the cross-fade

## Goal

Does the cross-fade remove the jump of the pose at a change of clip, on real characters in a real fight, interruptions
included? Do the walk and the run of each character start on the same foot, which the in-phase start relies on?

## Setup

- One binary, launched twice at the same time: `./projet-alpha --load-demo animation-debug --window-less
  --set-vk-layers=VK_LAYER_KHRONOS_validation`, each with its own configuration, cache and CEF directories. 75 s.
- A temporary trace in `SkeletalAnimator::update()` (removed since) wrote, at every logic cycle, the largest move of a joint
  in model space since the cycle before, over the height of the joints' box at the first cycle. An environment variable set
  every fade to 0 and every start to the first frame on the "cut" side.
- 19 animators: 4 paladins of 4 meshes, a revenant, a fox, the demo's own model. The fights are drawn at random: the two
  sides do not hold the same sequence of clips, so the table compares the WORST case of each kind of change.
- The same trace sampled the feet joints of every clip at 64 phases once.

## Results

Largest move of a joint in one logic cycle, in % of the height (n = number of changes seen, per animator):

| Change | Cut, n | Cut, worst | Fade, n | Fade, at the change | Fade, worst of the next 0.5 s |
|---|---|---|---|---|---|
| paladin idle_1 → run_1 | 13 | 49.03 | 9 | 3.26 | 11.21 |
| paladin idle_1 → walk_1 | 7 | 42.83 | 8 | 2.63 | 8.26 |
| paladin run_1 → impact_1 / 2 / 3 | 12 | 87.48 | 8 | 9.91 | 21.58 |
| paladin walk_1 → impact_1 / 2 / 3 | 4 | 65.85 | 5 | 7.24 | 18.99 |
| paladin walk_1 → run_1 | 4 | 50.79 | 4 | 4.50 | 21.58 |
| paladin run_1 → walk_1 | 1 | 43.95 | 1 | 4.26 | 7.07 |
| paladin impact → idle_1 | 16 | 28.31 | 13 | 0.58 | 11.21 |
| revenant idle → run | 1 | 30.27 | 1 | 0.66 | 3.05 |
| revenant run → walk | 1 | 27.41 | 1 | 3.66 | 3.66 |
| revenant walk → fire | 4 | 32.52 | 4 | 3.71 | 8.10 |
| revenant fire → idle | 23 | 9.19 | 23 | 0.18 | 3.90 |
| fox Survey → Walk | 2 | 35.81 | 2 | 0.96 | 8.11 |
| fox Walk → Survey | 2 | 40.64 | 2 | 10.43 | 10.43 |

Inside a clip, away from any change: paladin run_1 8.94, walk_1 3.83; revenant run 4.59, walk 3.34; fox Walk 11.48.

Up to 4 clips mixed at once were seen on the fade side. The four meshes of each paladin gave the same numbers.

Feet, walk against run (correlation of the forward travel over a cycle):

| Character | At the same phase | Best | Offset of the best |
|---|---|---|---|
| paladin | +0.94 | +0.96 | 0.97 cycle |
| revenant | +0.75 | +1.00 | 0.11 cycle |
| fox | +0.30 | +0.30 | 0.02 cycle |

0 `VUID-` on the two sides, the validation layer loaded. One `[Error]` on the two sides, from the console command of the lot
itself (`playClip` not bound: a default value of the wrong type), fixed before the end of the lot.

## Observations

- At the change itself nothing is left but the movement the clip already had. The worst step of the following 0.5 s belongs to
  the hurt reaction: 0.1 s is 6 cycles, and an ease crosses the gap 1.5 times faster at its middle.
- The step of a fade shrinks with its duration: a longer fade for a reaction is a matter of look, not of correctness.
- The revenant's run was cut 0.11 cycle later than its walk: the same foot, not the same instant.

## References

- `docs/subsystems/animations/08-skeletal-cross-fade.md`, `docs/todo/skeletal-animation-blending.md`.
