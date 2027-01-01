---
id: 2027-01-01-apple-m6-grab-pass-read-bounded-on-each-axis
title: "The displaced read bounded on each axis, the JSON scenes and the unknown names, on macOS"
date: 2027-01-01
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@81bb6fc2b7b874069fcec1c97404e63e9df17dcb
  emeraude-engine: develop@d95a5fb874711952623cf0916df44867d97b500b
  emeraude-base: develop@913009a7e33a16e27411656ae5ab2fba8cddd7a9
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: unknown
supersedes: [2027-01-01-apple-m6-grab-pass-read-bounded-at-the-edge]
tags: [validation, water, ocean, refraction, grab-pass, transmission, camera, console, scene, json, mcp, macos]
---

# The displaced read bounded on each axis, the JSON scenes and the unknown names, on macOS

## Goal

Are the marks of the side edges gone with each axis bounded alone, the streaks still gone, a glass unchanged? Do several
JSON scenes and the refusal of an unknown material behave as on Linux?

## Setup

- The setup of the run this one supersedes (`terrain` at +0.25, +1 and +1.7 m, the glass dish of `asset-loader`), screen-space
  lane, window-less, the validation layer loaded. "Before" and "one factor" are the pictures of that run.
- One launch at a time, no build beside them. Load average over one minute, 12 cores, read before the launches: 1.8 to 4.2; not
  read around two of the three launches of the sea.

## Results

- Release and Debug: 0 error, 0 warning; `default` started once in each, HDR true.
- The sea, three launches, eyes within 1 cm. Left / middle / right: mean horizontal gradient of the luminance, rows 440 to 719,
  columns 0 to 15, 300 to 979, 1264 to 1278. Correlation: between a row and the row 10 below it, rows 630 to 709.

| Eye | Version | Correlation | Left / middle / right |
|---|---|---|---|
| +0.25 m | before | 0.633 | 0.59 / 1.03 / 0.69 |
| | one factor | 0.280 | 2.43 / 1.22 / 2.15 |
| | each axis alone, three launches | 0.387, 0.355, 0.322 | 0.96 / 1.16 / 1.17, 0.83 / 1.00 / 0.79, 0.92 / 1.02 / 0.87 |
| +1.00 m | before | | 1.36 / 1.74 / 1.66 |
| | one factor | | 2.55 / 1.74 / 2.43 |
| | each axis alone | | 1.66 / 1.76 / 1.23, 1.15 / 1.56 / 1.25, 1.34 / 1.75 / 1.48 |
| +1.70 m | before | | 1.75 / 2.14 / 1.67 |
| | one factor | | 2.23 / 2.09 / 2.48 |
| | each axis alone | | 1.77 / 2.09 / 1.74, 1.64 / 2.13 / 1.54, 1.62 / 2.13 / 1.56 |

- By eye: no upright streak at the bottom, no wavy mark on the left nor on the right at the three heights. The bed at +0.25 m has
  soft, broad, roughly upright folds, a little more drawn out than with one factor.
- **A faint residue, one launch of three, +0.25 m only, seen magnified seven times**: a light line 1 to 2 pixels wide at the left
  edge, the last 2 to 3 columns on the right shifted in small steps (column gradients 2.15, 1.64, 1.04 for columns 0 to 2).
- The glass dish at equal pitch (-0.967°), pixels above 8 of 255: 0 within the launch; against "before" 0 in rows 0 to 639 and 730
  to 738 in rows 640 to 719 (largest 97 to 100); against one factor 1.
- Scenes: three JSON scenes in one run made; the second opened again refused, made after its deletion; `setGround(NoSuchMaterial)`
  refused, the ground not changed; `setGround(default)` accepted.
- `mcp-conformance`: 2582 checks passed, 0 failed with `default` active (2495 without a demo); `console-conformance`: 6950 / 0
  (6666 without a demo). 6962 on Linux and Windows: the 12 others not looked into.
- The eight launches: exit 0, 0 `VUID-`, 0 "Unable to compile shader", "Log file closed properly"; three `[Error]`, those of the
  refused scene.

## Observations

- `Core.openFiles()` answers "1 of 1 file(s) taken by the opening pipeline." for the refused scene: the refusal is in the
  journal only.
- The picture changes with the instant of the waves: one launch is not enough for these numbers.

## References

- `docs/subsystems/saphir/14-color-projection-code-generation.md` § The displaced read stays in the picture; runs `2027-01-01-rtx-3070-ti-grab-pass-read-bounded-on-each-axis`, `2027-01-01-rtx-3070-ti-scenes-from-json-and-unknown-names`.
