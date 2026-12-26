---
id: 2026-12-26-apple-m6-weave-of-the-march
title: The weave of the march corrected in the smoke, look and cost, Apple M6
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "'Apple M6', driver 'MoltenVK' (1.4.2), Vulkan 1.3.357"
build: Release
heads:
  projet-alpha: main@3c9886d2
  projet-alpha.data: main@4972705
  emeraude-engine: develop@bc25d498; "before" is develop@e0e1ca33
  emeraude-base: develop@1026c92
idle: false (nobody at the machine and nothing else launched; the animated wallpaper of the system and a terminal ran, load 1.79, the GPU 9 % busy before the launch)
supersedes: []
tags: [validation, explosion, smoke, volumetric, dither, cost]
---

# The weave of the march corrected, on Apple M6

## Goal
Is the diagonal hatching seen on this machine (run `2026-12-26-apple-m6-lit-smoke-of-the-explosions`) gone, and what do nine rays cost instead of four?

## Setup
As in that run, which is the "before": the same script, the same 13 pictures with the validation layer, then the cost in a launch without it.

## Results
- Build: 0 error, 0 warning. Layer proven inserted: 0 `VUID-`, 0 `[Error]`. "13 pictures; 0 wrong".
- Barrel by a lamp by night at 1000 ms, box x 480-620, y 300-400, enlarged 6 times: the dots and the sharp diagonal lines are gone. Difference of a pixel to its four
  neighbours, 90th percentile, out of 255: 2.39 → 1.75 (desktop, corrected: 1.83). Mean level 135.9 → 136.1.
- By day at 1000 ms, box x 560-700, y 230-330: no hatching before nor after; 1.33 → 1.08 (desktop, corrected: 1.25). Mean level 112.1 → 112.2.
- Average of the GPU zone `VolumetricMediaEffect`, mean of two readings, ms:

| | 130 ms | 330 ms | 1000 ms |
|---|---|---|---|
| day, before → after | 2.026 → 2.065 | 2.767 → 2.780 | 4.278 → 4.310 |
| night, before → after | 1.979 → 2.027 | 2.726 → 2.722 | 4.175 → 4.175 |

## Observations
- No cost to be seen: 0.05 ms at most, and two readings of one launch differ by up to 0.1. One launch of each.
- The contours and the folds of the smoke are very slightly softer by night.
- Two or three wide and soft diagonal bands remain in that box, seen only enlarged; the desktop has the same. Whether they are the shape of the smoke or a rest of
  the pattern is not established.
- Not run: Debug, a window.

## References
- Graphics doc 52 § The weave of the march; run `2026-12-26-rtx-3070-ti-weave-of-the-march`.
