---
id: 2026-12-30-rtx-3070-ti-gaze-hips-turned-away
title: The head of a character whose clip turns the hips away from what it looks at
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
tags: [animation, skeletal, gaze]
---

# The head of a character whose clip turns the hips away from what it looks at

## Goal

A check of the captures of [`2026-12-30-rtx-3070-ti-gaze`](2026-12-30-rtx-3070-ti-gaze.md) found cycles where the head left its target for the clip, the target at the side of the
character. Why, and does the correction hold the head on the right side?

## Setup

- The downstream testbed, `animation-debug model=gaze`, `--window-less --disable-cef --set-vk-layers=VK_LAYER_KHRONOS_validation`, own configuration, caches and ports.
- `recordNodePhysics()`, cycles 120 to 1819, on four rods: the head of the character that watches, the head of the one that plays the same clips without a target, and, for this run
  alone, the hips and the last joint of the spine of the first one. The place of the ball comes from the course of the demo.
- Before: the commits above. After: `GazeTurner::turn()` reads the side of the target from the way the character faces.

## Results

Azimuths in degrees, positive to the left of the character. The cycles where the ball is within 75° of him (1617 of 1700):

| | Before | After |
|---|---|---|
| Head off the ball, worst cycle | 176.7 | 71.5 |
| Cycles over 75° off | 57 | 0 |
| Cycles over 25° off | 181 | 180 |
| Largest turn of the head in one cycle | 6.43 | 1.73 |

At cycle 350: ball +70, hips -89, spine -91, head of the witness -123. Head: -104 before, -1 after.

Every launch: exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- `idle_1` turns the pelvis 90° to the right and brings it back. A target 70° to the left is then 159° from the hips: out of the limits of the joints (counted from the hips), within the
  reach (judged from the way the character faces). The correction faded between 140 and 170° there, as for a target straight behind, and the reach still said "watched".
- The cycles over 25° stay: turned that way he cannot look further to the left. He looks as far as he can, as Unreal Engine 5 and Unity do.

## References

- Animations doc 12, base source-tree doc 49; tests `AnimationGaze.hipsTurnedAwayLeaveTheHeadOnTheSideOfTheTarget` (failed before) and `hipsThatGoRoundNeverThrowTheHead`.
