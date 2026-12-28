---
id: 2026-12-27-rtx-3070-ti-smoke-out-of-the-mirror
title: A smoke of sprites taken out of the screen-space reflections, picture and cost, RTX 3070 Ti
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@93640271
  emeraude-engine: develop@ac66b091 ("before"), the same with the change of SSR, uncommitted at the time of the run ("after")
  emeraude-base: develop@cde7bc5
idle: true
supersedes: []
tags: [reflections, particles, smoke, screen-space]
---

# A smoke of sprites taken out of the screen-space reflections

## Goal
Is a smoke still mirrored as a paint on the wall behind it, is a scene without smoke unchanged, and what does it cost?

## Setup
Release, `--window-less`, 1280 × 720, a settings copy, screen-space lane unless said.

- **The mirror**: `light-and-shadow-debug particles=smoke,mirror-ground=true`, the start pose, 4 screenshots from 3 s after the load, no temporal anti-aliasing. Again with `PostProcess.disable(Fog)`: the frame then does not keep the light of the sprites.
- **The road**: `city revenants=0`, the clock at noon and stopped, the player at (24, 1, 0) looking at (24, 2, −60), f/8, 1/250 s, ISO 100, the anti-aliasing on, a missile fired, 12 consecutive captures 0.25 s later.
- **Without smoke**: `light-and-shadow-debug mirror-ground=true`, 4 screenshots of each side.

## Results
- The mirror, before: the smoke is painted on the reflected box, down to its lower edge. After: no smoke in the mirror, the box and the trunk are reflected beside it. The same without the fog.

| The reflected box, mean RGB of 255 | Without smoke | Smoke, before | Smoke, after |
|---|---|---|---|
| Beside the smoke | 89.4, 36.9, 21.0 | 97.4, 42.7, 25.7 | 91.6, 37.6, 21.1 |
| Behind the smoke | 88.6, 37.2, 20.6 | 228.8, 210.9, 185.8 | 9.8, 7.8, 5.6 |

- The road, before: a bright patch under the trail, its border cut in steps. After: none.
- Without smoke: 0.02 to 0.05 level of mean difference between the two programs, 0.03 to 0.05 between two pictures of one (the first picture of a launch set aside: it holds the messages of the loading).
- The ray-traced lane is untouched: it reflects the whole box, and no smoke.

The layer loaded, 0 `VUID-`: the mirror with and without fog, `city` with a missile, `reflexion-debug`, `beams`, `particles`, the mirror in the ray-traced lane. With the synchronization checks (`VK_LAYER_VALIDATE_SYNC=1`, listed as active by the
layer), the mirror: 0 `SYNC-HAZARD`.

## Cost
The GPU profiler, no layer, the frame rate free, no temporal anti-aliasing; the two programs one after the other in turn, one launch per column, each number the median of the launch in ms (40 readings 0.2 s apart; 12 readings 0.8 s apart for the launches
1 and 2 with the smoke). No build and no other instance; the desktop session was open.

| The mirror scene | Before 1 | After 1 | Before 2 | After 2 | Before 3 | After 3 |
|---|---|---|---|---|---|---|
| Without smoke, post-processing chain | 2.393 | 2.407 | 2.393 | 2.404 | | |
| Without smoke, frame | 4.457 | 4.438 | 4.457 | 4.405 | | |
| With the smoke, post-processing chain | 2.389 | 2.425 | 2.399 | 2.415 | 2.402 | 2.424 |
| With the smoke, frame | 5.929 | 6.030 | 6.082 | 6.170 | 5.941 | 5.990 |

The chain costs about 0.01 ms more without smoke and 0.02 ms more with it, the same way in every pair, and less than what one reading differs from the next. The frame with a smoke moves with the smoke itself: nothing is concluded from it. Only the trace
of these reflections has a zone of its own (0.28 to 0.31 ms on both sides): the resolve and the pyramid are read through the chain.

## Again on the published base
The reversed depth of the views came in between (engine `develop@fea7345e`, projet-alpha `main@4e871bbd`): the change was laid over it and the pictures taken again, on both sides, on 2026-12-28.

- The reflected box: behind the smoke 230.1, 213.2, 187.5 before and 9.6, 7.7, 5.6 after; beside it 99.6, 43.7, 25.6 and 88.1, 36.9, 20.4. Without smoke: 0.004 to 0.04 of mean difference, 6 to 7 pixels off by more than 24, against 30 between two pictures of one launch.
- 0 `VUID-` with the layer loaded: the mirror (0 `SYNC-HAZARD`), `city` with a missile, `reflexion-debug`, `water-world`. The cost was not taken again.

## Observations
- Behind a dense smoke the reflection of the box is missing: the picture does not hold what is hidden. The ray-traced lane has it.
- `particles` ended with one error line of the test itself: two instances took a screenshot in the same second and the second file was refused.

## References
Graphics doc 13-12 § 11, `docs/subsystems/graphics/13-12-post-processing-effects/11-ssr.md`; runs `2026-12-27-rtx-3070-ti-smoke-in-full-sun`, `2026-12-27-apple-m6-smoke-in-full-sun`.
