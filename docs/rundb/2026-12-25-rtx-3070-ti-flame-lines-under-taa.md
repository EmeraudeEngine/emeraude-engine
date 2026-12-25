---
id: 2026-12-25-rtx-3070-ti-flame-lines-under-taa
title: The thin lines across the volumetric flame come from the temporal anti-aliasing - before, two corrections, cost
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K, 128 GB, NVIDIA RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@46adbd9f
  emeraude-engine: "develop@5ef4099a (before), develop@0c012167 + the correction, not pushed (after)"
  emeraude-base: develop@aa9b811
idle: true
supersedes: []
tags: [fire, volumetric, taa, ghosting]
---

# The thin lines across the volumetric flame come from the temporal anti-aliasing

## Goal

An Apple M6 and an RTX 3500 Ada drew thin dark lines across the flame, this machine did not. Where do they come from, and does the
flame's own request to the anti-aliasing remove them?

## Setup

- `game-logic`, `fire=volume`, headless 1280 × 720, the camera at (-5, 0.6, 7) looking at (-5, 1.9, 4), 3 m from the fire, the
  screen-space lane, the validation layer loaded. `TemporalAA/Enabled` true; it was FALSE in the settings of this machine, true in the
  two others'.
- Line: the second difference over 3 pixels of the 8-bit mean, its median along each row over the flame, the largest row.
- Trembling: 10 consecutive frames (`temporalCapture`), the logic paused, peak to peak of each pixel, x 480 to 800, y 100 to 680.
- Cost: no layer, the profiler on, 40 readings, volume and sprite alternated twice in one launch, two launches. The variant of the
  anti-aliasing that reads the flame's request is recorded with the volume only.

## Results

| State | Line on the horizon (one value per picture) | Trembling, paused: mean, share > 8, most |
|---|---|---|
| Anti-aliasing off | none there (0.7, 1.1, 4.0 on other rows: the flame's own edges) | not measured |
| Before | 37.2, 4.0, 1.3 | not measured; no line in the paused picture |
| History replaced where the flame is | 0.5, 0.7, 0.8, 0.8 | 1.72, 4.0 %, 136 |
| History clipped where the flame is (kept) | 0.5, 1.0, 1.2, 1.3 | 0.27, 0.09 %, 57 |

The rest of the picture trembles by 0.30 on average in both. Ray-traced lane with the correction: no line, 0.22, 0.05 %, 112.

| Zone, median [least - most] in ms | Volume | Sprite |
|---|---|---|
| `TAAEffect`, launch 1 | 0.110 [0.109 - 0.157], 0.111 [0.110 - 0.298] | 0.089 [0.088 - 0.135], 0.089 [0.087 - 0.135] |
| `TAAEffect`, launch 2 | 0.111 [0.109 - 0.157], 0.111 [0.110 - 0.158] | 0.089 [0.088 - 0.135], 0.090 [0.088 - 0.136] |

`VolumetricMediaEffect` with its two-channel target: 0.60, 0.55, 0.62, 0.67 ms (0.56 to 0.62 before, `…-volumetric-flame-cost-and-light`).
The fire switched to its sprite during a capture: the next frame holds nothing of the flame. 0 `VUID-`, 0 error, exit 0 everywhere.

## Observations

- The lines vanish when the logic is paused: the average has caught up with the flame. That is what tells an accumulation from a
  fault of the picture itself.
- An effect proven with the anti-aliasing off is not proven.

## References

- Graphics doc 13-12 § 06, *A volumetric flame asks for a CLIP*; graphics doc 49; the two validations of the same day.
