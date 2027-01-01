---
id: 2027-01-01-apple-m6-grab-pass-read-bounded-at-the-edge
title: "The displaced read of the grab pass bounded at the edge of the picture, on macOS"
date: 2027-01-01
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@98cba0e89c1f84097972aa6803d67184a13c1529
  emeraude-engine: develop@96dc7a6261d3bb58e36f4a0dce493e771fbd7148
  emeraude-base: develop@aa9602ce2a72b343be40a34b36d9cd1fbb3561c1
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: unknown
supersedes: []
tags: [validation, water, ocean, refraction, grab-pass, transmission, camera, console, mcp, macos]
---

# The displaced read of the grab pass bounded at the edge of the picture, on macOS

## Goal

Are the streaks over a sea gone on macOS (screen-space lane), is a glass away from the edges unchanged, and does the
camera lot (the HDR on by default, `Camera.enableEffect`) behave as on Linux?

## Setup

- The setup of `2026-12-31-rtx-3070-ti-grab-pass-read-bounded-at-the-edge`: `terrain` at +0.25, +1 and +1.7 m, the
  glass dish of `asset-loader`, then `default` for the camera. Window-less, the validation layer loaded.
- "Before": the engine's `e0e21e2c` (base `a75349e5`, testbed `4ae6443d`); `StandardResource` is the same as in `68748ef5`.
- "After": the heads above, where ONE factor bounds both axes.
- One launch at a time, no other instance of the testbed and no build beside them; the load was not read during the series.

## Results

- Release and Debug: 0 error, 0 warning.
- Eyes read back: (-579.555481, 200.25, -155.291428), (…, 201.0, …), (…, 201.699997, …), the same before and after.
- Before: upright streaks at the three heights. After: none, the bed drawn to the last row, softer and stretched there.
- Correlation between a row and the row 10 below it, rows 630 to 709: +0.25 m 0.633 before, 0.280 after; +1 m 0.291 and
  0.303, +1.7 m 0.259 and 0.284 (the streaks are shorter than the band there: the number does not separate them).
- **Found: thin bright wavy marks against the left and right edges**, "after" only, in the outer 35 columns or so, clearest
  at +0.25 m, fainter at +1.7 m.
- The glass dish, pixels above 8 of 255: two pictures of one launch 0 to 3; before / after, cut by the lower edge, 0 to 3 in
  rows 0 to 639 and 723 to 731 in rows 640 to 719; whole in the picture, 0 and 1.
- Camera: `"effects":{"HDR":true,"depthOfField":false,"motionBlur":false}`; `enableEffect` false then true: "Camera 'Eyes' HDR
  OFF.", "Camera 'Eyes' HDR ON."; an unknown effect refused: "Argument 'effect' expects one of: HDR, Bloom, DepthOfField,
  MotionBlur, got 'Nothing'.". `mcp-conformance`: 2582 checks passed, 0 failed.
- The 11 launches: exit 0, 0 `VUID-`, 0 `[Error]`, "Log file closed properly"; 0 "Unable to compile shader" in the eight where
  it was counted, every one of the new version included.

## Observations

- The marks of the side edges are made by the one factor of this version; each axis is bounded alone since
  (`2027-01-01-rtx-3070-ti-grab-pass-read-bounded-on-each-axis`). Not run on macOS with that correction.
- `asset-loader` did not aim at the same place with an empty cache directory (pitch -21.31°, the dish whole) and with warm
  caches (-0.97°, the dish cut): pictures were compared at equal framing only.

## References

- `docs/subsystems/saphir/14-color-projection-code-generation.md` § The displaced read stays in the picture; the item
  `docs/todo/sea-streaks-for-an-eye-at-the-waterline.md`.
