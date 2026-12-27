---
id: 2026-12-27-apple-m6-smoke-of-sprites-in-the-fog
title: A smoke of particles takes the fog at its own distance, on macOS
date: 2026-12-27
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@d4318399, its data at f10eeb6
  emeraude-engine: develop@363d9b72 before, develop@fffb4414 after
  emeraude-base: develop@be18a82
idle: true (load over one minute between 0.58 and 1.48 before each launch, nothing else running)
supersedes: []
tags: [particles, smoke, fog, performance, gpu, macos]
---

# A smoke of particles takes the fog at its own distance, on macOS

## Goal
Does the grid of the air (graphics doc 58) work through MoltenVK, is the cut in the smoke gone there, and what does it cost on that GPU?

## Setup
Screen-space lane, `--window-less`, 1280 × 720, `--disable-cef`. The library loaded by each side was read from the running process.
- The validation layer, with the anti-aliasing: `light-and-shadow-debug particles=smoke` with each of the two fogs, `sky-lab`, `forest`, `city` with a missile fired.
- The pictures: no layer, the anti-aliasing on, the exposure automatic, 12 consecutive pictures about 6.7 s after the load, one launch a side.
- The first launch: a copy of the program at a new path, the engine's cache empty.
- The cost: no layer, no vertical synchronization, no limit, the anti-aliasing off, the profiler on; two launches a case in the order after, before, after, before; 12 readings a launch, each the mean of about a second, from 20 s after the load.

## Results
The build: 0 error, 0 warning. The layer loaded in the five launches, 0 `VUID-`, 0 error line.

The step of brightness inside the smoke at the side of the box, the largest of the three channels, in levels of 255: 133.2 before, 5.3 after, 5.3 after with the fog disabled.

By eye: no cut along the trunk, the box or the horizon, with either fog (one picture each for the closed form); one picture each of `sky-lab` and `forest`, nothing wrong; the smoke and the dust of the missile look right.

The first launch, seconds after the line "successfully loaded":

| | |
|---|---|
| Until about 16 | `screenshot()` answers no path, three calls in a row |
| 16.2 | the smoke is cut, step 91 |
| 18.9 | step 29 |
| 19.6 | step 4.0 |

The cost, milliseconds, the median of each launch:

| Scene | Zone | Before | After |
|---|---|---|---|
| Smoke in the fog | Frame | 22.30, 22.03 | 22.40, 22.32 |
| | `ScenePass` | 15.72, 15.56 | 14.04, 13.99 |
| | `AirGrid` | | 1.70, 1.75 |
| Fog, no smoke | Frame | 13.45, 13.50 | 13.62, 13.49 |
| | `ScenePass` | 7.01, 7.06 | 7.16, 7.04 |
| | `AirGrid` | | not recorded |

## Observations
- The step left at the side of the box is the one without fog.
- With the smoke, + 0.2 ms on the frame, inside the spread of one launch (21.2 to 23.2 ms: the smoke moves). Without a smoke, + 0.08 ms, inside the noise.
- `AirGrid` reads 1.7 ms while `ScenePass` loses 1.6 ms. Not proven: on this GPU the zone may take in time which was counted in `ScenePass`. The frame is the figure to keep.
- On an empty cache no picture could be taken for about 16 s. The build of before refused its first picture too; its time was not taken.
- A teal tint in the shaded part of the missile's smoke is in the build of before too.
- Not run: Debug, the unit tests, other demos, the memory.

## References
Graphics doc 58. Runs `2026-12-27-rtx-3070-ti-smoke-of-sprites-in-the-fog`, `2026-12-27-rtx-3070-ti-cost-of-the-air-grid`.
