---
id: 2026-12-25-apple-m6-perceptual-quality-factor
title: The perceptual quality factor on macOS — builds, console contract, panorama, pictures at 1 and at 0
date: 2026-12-25
kind: validation
machines:
  - hardware: "Mac mini, Apple M6, 16 GB unified memory"
    os: "macOS 27.3.1, Apple clang 21.0.0"
    driver: "Apple M6 (vendor 0x106b, driver com.apple.AGXG18G 363.5.5), MoltenVK 1.4.2 (as reported, not the raw line of the log)"
build: Release
heads:
  projet-alpha: main@407e4be3 + the patch of the lot this run verifies (sha256 99868c56…)
  emeraude-engine: develop@2f7cd996 + the patch of the lot this run verifies (sha256 d25de620…)
  emeraude-base: develop@4dd1a6b
idle: true (timed runs only once a system daemon had calmed down; CPU sampled every 5 s, nothing but the application above 20 %)
supersedes: []
tags: [performance, camera, clouds, macos]
---

# The perceptual quality factor on macOS

## Goal

Does the lot build on macOS, does the factor follow the motion of the camera there, and does its lowest level show?

## Setup

`sponza`, then `terrain` with `day-duration=100000,start-phase=25`, `--window-less` (1280×720), screen-space lane, a copy of the settings
(temporal anti-aliasing on), one instance at a time, one launch per demo for the timings. A script drives the console: the factor at rest, four refused
values, 0 / 0.5 / 1 forced, the images per second still at 1 and at 0, then a panorama held at 1 and a panorama which follows the motion, twice each. The
layer runs are separate launches.

## Results

- From scratch, Release and Debug: 973/973, 0 error, 0 warning. The Debug binary was not run.
- The script: `RESULT: all passed` on both demos, with and without the validation layer. Layer proven loaded, 0 `VUID-`, 0 `[Error]`, exit 0, four launches.

| Images per second | `sponza` | `terrain` |
|---|---|---|
| Still, factor 1 | 29.5, 29.5 | 12.3, 12.0 |
| Still, factor 0 | 33.6, 33.5 | 18.2, 18.0 |
| Panorama held at 1 | 42.0, 42.4 | 20.2, 20.2 |
| Panorama which follows the motion | 46.9, 46.8 | 25.3, 25.6 |
| Lowest factor reached | 0.08, 0.09 | 0.11, 0.09 |

Pictures A (1), B (1), C (0), share of the pixels more than 40 levels apart on one channel at least:

| Zone | 1 against 1 | 0 against 1 |
|---|---|---|
| `sponza`, whole picture | 0.016 % | 0.019 % |
| `terrain`, whole picture (the wind blows) | 9.26 % (layer: 8.19 %) | 7.55 % (layer: 7.81 %) |
| `terrain`, sky only (x 320-720, y 0-180) | 0.00 % | 0.81 % (layer: 0.80 %) |

No colour shift: the means of the three pictures are within 0.4 / 255.

## Observations

- ⚠️ **The clouds showed the lowest level**: on a still picture at 0 their edges became doubled or dotted and the outline moved a little. Judged on
  still pictures only. Answer, the same day: the steps along the view no longer follow the factor, those toward the sun still do (graphics topic 47).
- The large black patches on distant ridges, seen from 150 m above the start, are the shadows of the clouds, at 1 as at 0: with
  `Clouds/ShadowsEnabled` at false the near-black pixels of that band go from 3.6 % to 0.
- Not run: the Debug binary, the windowed mode, a comparison with the build without the lot, the relief by mesh shading, RTGI, RTAO.

## References

- Graphics topic 47; the run on the other platform: `2026-12-25-rtx-3070-ti-perceptual-quality-factor`.
