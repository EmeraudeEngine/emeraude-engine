---
id: 2027-01-01-rtx-3500-ada-grab-pass-read-bounded-on-each-axis
title: "The displaced read bounded on each axis, the JSON scenes and the unknown names, on Windows; the application starts again"
date: 2027-01-01
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, GPU NVIDIA RTX 3500 Ada Generation Laptop 12 GB"
    os: "Windows 11 Pro, build 10.0.26300"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@81bb6fc2b7b874069fcec1c97404e63e9df17dcb
  emeraude-engine: develop@d95a5fb874711952623cf0916df44867d97b500b
  emeraude-base: develop@913009a7e33a16e27411656ae5ab2fba8cddd7a9
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: unknown
supersedes: [2027-01-01-rtx-3500-ada-grab-pass-read-bounded-at-the-edge]
tags: [validation, water, ocean, refraction, grab-pass, transmission, camera, console, scene, json, mcp, windows, crash, msvc]
---

# The displaced read bounded on each axis, the JSON scenes and the unknown names, on Windows; the application starts again

## Goal

Does the published head start on Windows? Are the marks of the side edges gone with each axis bounded alone, the streaks
still gone, a glass unchanged? Do several JSON scenes and the refusal of an unknown material behave as on Linux?

## Setup

- The setup of the run this one supersedes, ray-traced lane, the published binaries, nothing replaced by hand, MSVC
  19.44.35230. "Before" and "one factor" are the pictures of that run.
- Read just before the launch of the sea: processor 3 %, GPU 1 %; not read during it nor before the others.

## Results

- Release and Debug: 0 error, 0 warning. **`default` starts in each** (one launch each): HDR true, exit 0, 0 `VUID-`, 0 `[Error]`.
- The sea, one launch (columns and rows as in `2027-01-01-apple-m6-grab-pass-read-bounded-on-each-axis`):

| Eye | Version | Correlation | Left / middle / right |
|---|---|---|---|
| +0.25 m | before | 0.4646 | 0.64 / 1.07 / 0.37 |
| | one factor | 0.2364 | 1.66 / 1.17 / 1.19 |
| | each axis alone | 0.1733 | 0.57 / 1.09 / 0.60 |
| +1.00 m | before | 0.2934 | 1.26 / 1.68 / 1.28 |
| | one factor | 0.2991 | 2.38 / 1.71 / 1.69 |
| | each axis alone | 0.2389 | 1.23 / 1.66 / 1.27 |
| +1.70 m | before | 0.3176 | 1.57 / 2.06 / 1.51 |
| | one factor | 0.2549 | 2.33 / 2.06 / 2.42 |
| | each axis alone | 0.2600 | 1.53 / 1.84 / 1.16 |

- By eye (the side edges magnified eight times): no upright streak, no wavy mark, nothing new at the top, at the three heights.
- The glass dish at equal pitch (-0.967°), pixels above 8 of 255: 3 to 51 within the launch; against two "before" launches 0 to 63 in
  rows 0 to 639 and 785 to 795 in rows 640 to 719 (largest 132); against one factor 46 to 89 (largest 30).
- Scenes: three JSON scenes in one run made; the second opened again refused, made after its deletion; `setGround(NoSuchMaterial)`
  refused, the ground not changed; `setGround(default)` accepted.
- `mcp-conformance`: 2582 checks passed, 0 failed with `default` active (2495 without a demo); `console-conformance`: 6962 / 0
  (6666 without a demo).
- Every launch: exit 0, 0 `VUID-`, "Log file closed properly"; three `[Error]`, those of the refused scene.
- The other `constexpr` array with a pointer to member (`BodyPhysicalProperties::setProperties()`): laid out right, a stride of 24
  for a structure of 24 (the class has one base, its pointer to member is 8 bytes). Read in the layout report and the
  assembly of a Release compilation; Debug by a program of the same shape only.

## Observations

- `Core.openFiles()` answers "1 of 1 file(s) taken by the opening pipeline." for the refused scene: the refusal is in the
  journal only.

## References

- `docs/caution-points.md` § MSVC lays a constexpr array of pointers to members out wrong;
  `docs/subsystems/saphir/14-color-projection-code-generation.md` § The displaced read stays in the picture; runs `2027-01-01-rtx-3070-ti-grab-pass-read-bounded-on-each-axis`, `2027-01-01-rtx-3070-ti-scenes-from-json-and-unknown-names`.
