---
id: 2027-01-01-rtx-3070-ti-taa-water-identity-on-a-shore
title: "The temporal anti-aliasing knows the water: the swell no longer smears on a shore"
date: 2027-01-01
kind: ab
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@81bb6fc2b7b874069fcec1c97404e63e9df17dcb
  emeraude-engine: develop@22578bf2f96d7123600c8153a7b2b982b3c81f73 (plus the change under test, not committed at the time of the run; "before" is a build of 17a21ac1)
  emeraude-base: develop@a40b00bf27c936fd17030c9a3fc7bbe03d3884d1
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: false
supersedes: []
tags: [ab, taa, water, ocean, temporal, defect]
---

# The temporal anti-aliasing knows the water: the swell no longer smears on a shore

## Goal

Does a history which remembers where it held water remove the foam left on the wet sand, at a low and at a high frame rate, without costing
the rest of the picture its accumulation?

## Setup

- `terrain`, `forest=false,clouds=false,start-phase=25,day-duration=100000`, window-less 1280 x 720, validation layer loaded, exposure pinned (f/8, 1/125 s,
  ISO 100), free fly, the body at (794.29, 204.00, 1763.57) looking at (803.54, 201.92, 1762.83), `Core/Video/FrameRateLimit` at 12, 60 or 200,
  bursts by `temporalCapture`.
- The eye in motion: the same shore at 60, a sideways key pressed after the second picture of a burst of 16, once each way; the metadata of the burst gives the position.
- Rejected pixels: `Core/Graphics/PostProcessing/TemporalAA/DebugView = 1`, parked, two bursts; the red pixels are counted.
- Other sessions worked on the machine: no duration was measured.

## Results

| Shore of `terrain` | Before | Since |
|---|---|---|
| 12 frames per second, 10 bursts of 4, the same swell on both sides: bursts with stripes of foam on the sand, by eye | 10 of 10 | 0 of 10 |
| 60 and 200 frames per second, 3 bursts of 12 each | not repeated here | no comb seen |
| 60, the eye sliding | a comb and grey marks above the foam | none seen |

| Rejected pixels, 60 frames per second | Before | Since |
|---|---|---|
| `forest` (`clouds=false`) | 3.56 / 3.60 % | 3.58 / 3.61 % |
| `water-world` | 0.02 / 0.02 % | 0.03 / 0.03 % |
| `liminal` | 0.00 / 0.00 % | 0.00 / 0.00 % |

Two other ways, measured on `forest` the same day: the water told by its speed 5.05 / 5.17 %, the same limited to what leaves 4.86 / 5.05 %.

The eye under the sea (two views, 60 frames per second, the final build): the same picture on both sides, by eye.

Every launch: exit 0, 0 `VUID-`, 0 `[Error]`, no shader refused.

## Observations

- One picture of 76 taken at 12 frames per second since the change shows a small comb INSIDE the water, beside the foam, gone in the next one. It is water over
  water, which the new rule does not touch. It was not seen in the 40 pictures of before, nor again in the 40 taken at the same swell. Cause unknown.
- Two counters of stripes were written and dropped: neither ranked that picture first. The counts of stripes above are read by eye.
- Not run: a smoke in front of or behind a sea, the GPU time, macOS, Windows, AMD.

## References

- Graphics doc 13-12 / 06, § The WATER is known by what it is.
- `2026-12-30-multi-wetness-ocean-gait-validation-on-windows`: the stripes at a low frame rate, first seen there.
