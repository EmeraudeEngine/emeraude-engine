---
id: 2027-01-01-rtx-3070-ti-grab-pass-read-bounded-on-each-axis
title: "The displaced read of the grab pass bounded on each axis alone: the marks of the side edges"
date: 2027-01-01
kind: validation
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@98822153256df3dfbf612f2527ef2de1ad5a7b7b
  emeraude-engine: develop@042b1d3351eb965b98331ab615815ef7ca570f96 (plus the change under test, not committed at the time of the run)
  emeraude-base: develop@913009a7e33a16e27411656ae5ab2fba8cddd7a9
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: false
supersedes: [2026-12-31-rtx-3070-ti-grab-pass-read-bounded-at-the-edge]
tags: [validation, water, ocean, refraction, grab-pass, transmission, defect]
---

# The displaced read of the grab pass bounded on each axis alone: the marks of the side edges

## Goal

Are the bright marks a macOS run found against the left and right edges on Linux too, are they made by the one factor
applied to both axes, and does bounding each axis alone remove them without bringing the streaks back?

## Setup

That of the run this one supersedes (`terrain`, the same place, eye heights and pinned exposure; the glass dish of
`asset-loader`), the validation layer loaded. Two launches of `terrain` with the correction. "Before" is the clamp,
"one factor" the version of the superseded run: their pictures are that run's.

## Results

Mean horizontal gradient of the luminance, rows 440 to 719 (left: columns 0 to 15; right: 1264 to 1278; middle: 300 to 979):

| Eye | Version | Left | Middle | Right |
|---|---|---|---|---|
| +0.25 m | before | 0.57 | 1.00 | 0.56 |
| | one factor | 1.35 | 1.00 | 1.03 |
| | each axis alone, two launches | 0.57, 0.70 | 1.04, 1.07 | 0.52, 0.60 |
| +1.00 m | before | 1.14 | 1.57 | 1.07 |
| | one factor | 2.19 | 1.63 | 2.50 |
| | each axis alone | 1.21, 1.21 | 1.69, 1.74 | 1.10, 1.23 |
| +1.70 m | before | 1.44 | 1.95 | 1.44 |
| | one factor | 2.07 | 2.02 | 2.16 |
| | each axis alone | 1.24, 1.69 | 1.85, 2.06 | 1.07, 1.30 |

- The side columns magnified four times at +0.25 m: thin bright broken lines with one factor, none with each axis alone.
- The streaks stay gone at the three heights (the lower parts of the pictures looked at one by one). Correlation between a
  row and the row 10 below it, +0.25 m, rows 630 to 719: 0.46 before, 0.18 with one factor, 0.24 and 0.23 with each axis alone.
- The glass dish, pixels above 8 of 255 between "before" and the correction, nine pairs: 8 to 53 in rows 0 to 639 (two
  pictures of one launch: 23 to 33), 792 to 805 in rows 640 to 719, where the lower edge cuts the glass.
- Every launch: exit 0, 0 `VUID-`, 0 `[Error]`, "Log file closed properly"; 0 "Unable to compile shader" on `terrain`
  (not counted on the dish).

## Observations

- The marks were in the pictures of the superseded run: only the lower edge had been looked at.
- Not run: macOS and Windows with the correction, AMD, a material with a dispersion, `water-world`.

## References

- `docs/subsystems/saphir/14-color-projection-code-generation.md` § The displaced read stays in the picture; runs
  `2026-12-31-rtx-3070-ti-grab-pass-read-bounded-at-the-edge`, `2027-01-01-apple-m6-grab-pass-read-bounded-at-the-edge`.
