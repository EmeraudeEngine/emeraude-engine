---
id: 2026-12-25-rtx-3500-ada-relief-lot-validation
title: The relief and quality-factor lot on Windows, RTX 3500 Ada - builds, validation layer, lamps, forest, logic cycle
date: 2026-12-25
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD)"
    os: "Windows 11 (26H2)"
    driver: "NVIDIA 621.47; Intel 101.7095"
build: Release (and Debug for one run)
heads:
  projet-alpha: main@c2b16c64
  emeraude-engine: develop@150469d0
  emeraude-base: develop@4dd1a6b
idle: true for the images per second
supersedes: []
tags: [validation, lighting, vegetation, clouds, logic]
---

# The relief and quality-factor lot on Windows, RTX 3500 Ada

## Goal

Does the lot build, validate and look right on Windows, in both lighting lanes.

## Setup

MSVC, Release and Debug reconfigured. `--window-less` 1280×720, `--disable-audio`, one instance at a time. `sponza`: the depth resolve pass against the forward pass, same
pose, two pairs per lane, BY DAY. The assets two commits behind (shader effects and unused shaders only).

## Results

- Builds 0 error, 0 warning. clang-tidy 21.1.6: 55 TUs, 0 on the changed lines. cppcheck: 55 TUs, 0.
- Validation layer loaded, 0 `VUID-`, exit 0: `terrain`, `sponza`, `water-world`, `city`, `animation-debug` (ray-traced), `light-and-shadow-debug` (screen-space); Debug
  `sponza` ray-traced; `sponza` screen-space on the Intel UHD. One `[Error]` in all, `water-world` without an audio device (`Unable to allocate sources`).
- `sponza`, light missing: ray-traced 0.0232 and 0.0196 %, the same path against itself 0.0293 %; screen-space 0.0018 and 0.0008 %.
- `terrain` ray-traced, images per second, two readings: 460 m 53.9 - 54.2, 330 m 50.9, 760 m 55.2 - 55.5.
- Logic cycle of `terrain`, median, camera still for 60 s: 34.12 ms ray-traced; screen-space 33.01 and 33.59 ms, against 29.48 and 29.85 ms before the mixed forest.
- `terrain` at 460 m, linear luminance beyond / before the arc of the switch: conifers 0.0419 / 0.0237, broadleaves 0.0709 / 0.0322. The rectangles do not hold the same trees:
  an order of size.

## Observations

- An arc was visible at 460 m where the trees become imposters. Taken up the same day (`2026-12-25-rtx-3070-ti-imposter-shadows-and-switch-distance`), not run again on
  this machine.
- The logic cycle is twice the budget of 60 Hz (item `scene-publication-republishes-every-entity-at-every-cycle`); the 12 % since the mixed forest are not attributed (more visuals:
  one per species and cell).
- By day the lamps of `sponza` are too small a share of the light for this comparison to see one missing: the proof is the night one of the Apple M6 and RTX 3070 Ti runs.
- Not run: Debug on the other demos, a window, the Intel GPU on the other demos, motion judged by eye.

## References

- `2026-12-25-rtx-3070-ti-light-passes-without-a-margin`; graphics topic 24-15e.
