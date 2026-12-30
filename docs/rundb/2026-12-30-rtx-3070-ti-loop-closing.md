---
id: 2026-12-30-rtx-3070-ti-loop-closing
title: A rest clip that ends away from its start, the jolt of the head at every turn, before and after the loader closes it
date: 2026-12-30
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@1b5597e0 + the working tree of the lot
  emeraude-engine: develop@052787e1 + the working tree of the lot
  emeraude-base: develop@dc5ffac + the working tree of the lot
idle: false (builds, analysers and tests ran beside; the angles are read per physics cycle, whatever the time a cycle takes)
supersedes: []
tags: [animation, skeletal, loader]
---

# A rest clip that ends away from its start, the jolt of the head at every turn, before and after the loader closes it

## Goal

Does spreading the gap over the clip remove the jump at every turn, and does it change the gaits that are read from the clips?

## Setup

- The downstream testbed, `--window-less --disable-cef --set-vk-layers=VK_LAYER_KHRONOS_validation`, own configuration, caches and ports.
- `animation-debug model=gaze`, the character that watches nothing. A rod hangs from its head; `recordNodePhysics()` on it, 2340 cycles from cycle 120.
- Before: the binary of the heads alone. After: with `LoaderOptions::loopingClipNames`.
- The jolt of a cycle: how far the direction of the rod is from where the two cycles before it lead, in degrees. The rest clip lasts 3.667 s, 220 cycles: the cycles are read by their
  rank in it.

## Results

| Rank in the clip | Before | After | |
|---|---|---|---|
| 219 | up to 0.40° | up to 0.09° | |
| 0 | up to 0.09° | 0.00° | |
| 1 | 7.69 to 7.73° | 0.09° at most | the turn of the clip |
| 2 | 6.03 to 6.12° | 1.65° | |
| 3 | 0.13° | 0.05 to 0.08° | |
| 71 or 72 | 4.23 to 4.25° | 4.24 to 4.26° | a quick turn of the head, in the clip |

At the load: `The clip 'idle_1' ended 6.40799 degrees away from its start (target #35): spread over its 3.66667 s.`; `block_idle`, 1.96213 degrees over 1.4 s. The other clips named
are under 1°.

The gaits read from the clips, 614 lines of former launches against this one: the same digits, but `walk_1` (1.50944 to 1.50937 m/s, -2.00867 to -2.00818°) and `strafe_4` (3.32242 to
3.32243 m/s, -86.9662 to -86.965°).

Every launch after the change: exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- What is left at the rank 2 is a change of speed: the places meet, the slopes on both sides do not.
- The binary of before traced 15 `[Error]`: it refuses the skeleton files of the day, which have a key it does not know. Its gaits and its gaze were off; the clip of the rest was played
  all the same.
- The gap is 6.4° here and was given as 6.2° in the run of the gaze: that one was read on the head, this one is the widest of all the joints.

## References

- `Scenes/Loaders/ClipMaker.hpp`, scenes-loaders doc 02, base source-tree doc 50. Run `2026-12-30-rtx-3070-ti-gaze`.
