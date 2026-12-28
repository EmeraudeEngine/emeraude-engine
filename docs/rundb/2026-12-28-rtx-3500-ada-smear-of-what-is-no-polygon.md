---
id: 2026-12-28-rtx-3500-ada-smear-of-what-is-no-polygon
title: No trail behind the clouds and the additive sprites, on Windows
date: 2026-12-28
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@4cbb83f2
  emeraude-engine: develop@486bc015
  emeraude-base: develop@cde7bc5
idle: false (pictures alone, no timing)
supersedes: []
tags: [taa, clouds, volumetric-light, sprites, windows]
---

# No trail behind the clouds and the additive sprites, on Windows

## Goal
Does the change build and run clean there, and is the trail of the clouds and of the additive sprites gone?

## Setup
- `--window-less`, 1280 x 720, no web interface, screen-space lane, 60 images a second, temporal anti-aliasing on, validation layer proven loaded.
- `forest`: lens flare off, camera at (0, 18.8, 120) looking at (10, 45, 60), sideways key held 0.9 s, scene paused in motion, `temporalCapture(24)`, then a
  screenshot 2 s later.
- `game-logic fire=sprite`: camera at 4.5 m of the fire standing at (-5, 0, 4), scene paused, the same captures.
- The value: the greatest gap of the three channels between the first still frame and the settled picture, mean / 255, and the share of the pixels past 8.
- The two launches ran side by side, without audio.

## Results
Build (MSVC): 0 error, 0 warning. Both launches: 0 VUID, 0 error line, no shader refused, exit code 0.

| Scene | Zone | Mean | Past 8 |
|---|---|---|---|
| `forest`, strafe | rows 0 to 400 | 0.73 | 0.58 % |
| `game-logic fire=sprite` | flame alone, x 570 to 720, y 190 to 440 | 1.73 | 3.3 % |
| the same | flame and halo, x 520 to 760, y 150 to 450 | 1.90 | 5.0 % |
| the same | the paving below, x 440 to 840, y 440 to 720 | not reported | 27.6 % |

## Observations
- No trail on the edges of the clouds: the gap is in the leaves and in a thin line around the clouds. No outline of an older flame, no large square around the fire.
- `forest`: the mean is above the one of the RTX 3070 Ti (0.29) for the same share past 8; 56 % of the pixels differ by one level at least, 4.6 % by more than one. Not investigated.
- One pale line of about 10 pixels, at the upper right of the flame, is in the first still frame and gone from the settled picture.
- The paving under the fire sharpens once the picture is still: the pattern of light and shadow on the ground, not the flame; no picture of before to compare.
- **Not covered**: the marched fog (`forest` holds no `VolumetricScatteringEffect`, the command refused it), the water, a sprite explosion.

## References
- Graphics doc 13-12 § 06, *What is no polygon and moves*; the run of the change: `2026-12-28-rtx-3070-ti-smear-of-what-is-no-polygon`.
- Items `particles-and-translucents-report-no-motion`, `fire-particles-show-blocky-red-squares-at-their-edge`.
