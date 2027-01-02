---
id: 2027-01-02-rtx-3500-ada-histogram-metering-and-wet-sand
title: "The histogram metering and the sand behind a wave, on Windows"
date: 2027-01-02
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB + Intel UHD"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release (one functional round in Debug)
heads:
  projet-alpha: main@7e1c5fd3
  emeraude-engine: develop@d5bd6a0a (after); f5322ecc (before)
  emeraude-base: develop@67cebea5
  projet-alpha.data: main@78388986
idle: true (cost: GPU 0 to 3 %, CPU 0 to 17 % before the launches, one reading at 29 %, two empty)
supersedes: []
tags: [validation, auto-exposure, histogram, wetness, ocean, taa, windows]
---

# The histogram metering and the sand behind a wave, on Windows

## Goal

Do the two lots of 2027-01-02 hold on Windows, in the ray-traced lane, and what do they cost there?

## Setup

- The downstream testbed, 1280 x 720, its own configuration and caches. Validation layer inserted in the functional rounds, absent from the cost.
- Cost: `getGPUTimings`, averages per launch, 5 alternated pairs, medians. Shore at the pose of `2027-01-02-rtx-3070-ti-pale-sand-behind-the-waterline`.

## Results

- Release and Debug (MSVC 19.44): 0 error, 0 warning. Every launch: exit 0, 0 `VUID-`, 0 `[Error]`.
- Metering, `rejected` 0 at every reading:

| Scene | Nits | RTX 3070 Ti, same lane |
|---|---|---|
| `sponza` | 55.43 (ISO 6832) | 56.2 |
| `sky-lab`, noon | 5821.02 | 5824 |
| `sky-lab`, 22 h | 0.01145 | 0.0115 |
| Empty scene, then with its ground | 0, then 1590.2452 (ISO 100) | 1590.2 |
| `sky-lab`, noon, 1920 x 1080 | 5835.61 (+0.004 EV) | 5835 |

- The shore, 60 pictures a launch, counted by eye: pictures with a pale band or sliver of sand.

| | Before | After |
|---|---|---|
| 12 frames per second | 15 (7 more hold fainter traces, not counted) | 0 |
| 60 frames per second | 0 | 0 |

- Cost, ms, before and after:

| | Exposure pinned | Auto exposure |
|---|---|---|
| The frame | 4.948, 4.930 | 4.972, 4.955 |
| `ScenePass` | 2.207, 2.195 | 2.181, 2.187 |
| `DeferredLights` | 0.290, 0.289 | 0.290, 0.288 |
| `ToneMappingEffect` | 0.011, 0.011 | 0.046, 0.056 |
| `LuminanceHistogram`, inside it | no such zone | none, 0.016 |

## Observations

- With the exposure pinned nothing is metered: a cost of the metering is read with the auto exposure on.
- Thin lines one pixel wide stay in 9 pictures of 60 at 12 frames per second, after: item `taa-thin-lines-on-the-sand`.
- In 3 to 7 pictures the pale dry streaks of the sand are cut by sharp straight oblique edges, like steps, where the water has just withdrawn. Before as after: item `straight-steps-on-the-dry-wet-edge`.
- `sponza` in Debug refused its first screenshot ("No frame was presented within 5000 ms", the load not finished); one minute later it answered.

## References

- Graphics docs 13-12 § 49 and 63; the run `2027-01-02-apple-m6-histogram-metering-and-wet-sand`.
