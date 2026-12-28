---
id: 2026-12-28-apple-m6-smear-of-what-is-no-polygon
title: No trail behind the clouds and the additive sprites, on macOS
date: 2026-12-28
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91), as read on the other runs of the day"
    driver: "'Apple M6', driver MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release
heads:
  projet-alpha: main@4cbb83f2
  emeraude-engine: develop@486bc015
  emeraude-base: develop@cde7bc5
idle: false (pictures alone, no timing)
supersedes: []
tags: [taa, clouds, volumetric-light, sprites, macos]
---

# No trail behind the clouds and the additive sprites, on macOS

## Goal
Does the change build and run clean there, and is the trail of the clouds and of the additive sprites gone?

## Setup
- `--window-less`, 1280 x 720, no web interface, screen-space lane, 60 images a second, temporal anti-aliasing on, validation layer proven loaded.
- `forest`: lens flare off, camera at (0, 18.8, 120) looking at (10, 45, 60), sideways key held 0.9 s, scene paused in motion, `temporalCapture(24)`, then a
  screenshot 2 s later.
- `game-logic fire=sprite`: camera at 4.5 m of the fire standing at (-5, 0, 4), scene paused, the same captures.
- The value: the greatest gap of the three channels between the first still frame and the settled picture, mean / 255, and the share of the pixels past 8.

## Results
Build: 0 error, 0 warning. Both launches: 0 VUID, 0 error line, no shader refused, exit code 0.

| Scene | Zone | Mean | Past 8 |
|---|---|---|---|
| `forest`, strafe | rows 0 to 400 | 0.98 | 0.39 % |
| `game-logic fire=sprite` | box of the flame, x 514 to 714, y 157 to 409 | not reported | 6.3 % |
| the same | 100 pixels more on the right (a brick wall enters) | not reported | 15.6 %, 4.4 % at the last of the 24 captures |

## Observations
- No double edge nor trail on the clouds, no outline of an older flame, no large square around the fire.
- The edge of the flame is made of flat red blocks, the same in motion and settled, and the same on the other machines: no trail (second item below).
- The wall, the edges of the statue and the ground still sharpen at the first capture, 4 s after the camera's jump.
- **Not covered**: the marched fog (`forest` holds no `VolumetricScatteringEffect`, the command refused it), the water, a sprite explosion.

## References
- Graphics doc 13-12 § 06, *What is no polygon and moves*; the run of the change: `2026-12-28-rtx-3070-ti-smear-of-what-is-no-polygon`.
- Items `particles-and-translucents-report-no-motion`, `fire-particles-show-blocky-red-squares-at-their-edge`.
