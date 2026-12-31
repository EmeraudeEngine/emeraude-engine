---
id: 2026-12-31-rtx-3070-ti-grab-pass-read-bounded-at-the-edge
title: The displaced read of the grab pass bounded at the edge of the picture: the streaks over a sea
date: 2026-12-31
kind: validation
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@98cba0e89c1f84097972aa6803d67184a13c1529
  emeraude-engine: develop@68748ef5f6b6a1c7d6d14c16bed139312fd04a8f (plus the change under test, not committed at the time of the run)
  emeraude-base: develop@aa9602ce2a72b343be40a34b36d9cd1fbb3561c1
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: false
supersedes: []
tags: [validation, water, ocean, refraction, grab-pass, transmission, defect]
---

# The displaced read of the grab pass bounded at the edge of the picture: the streaks over a sea

## Goal

Where do the upright streaks at the bottom of the picture over a sea come from, from which height of the eye are they
gone, and does bounding the displaced read by a share of the room up to the edge remove them without changing a
transmitting surface away from the edges?

## Setup

- The testbed, Release, window-less 1280 × 720, the validation layer loaded, its own ports, folders and settings
  copy, the exposure pinned f/8, 0.008 s, ISO 100, free flight. The machine was in use (other sessions ran their own
  instances): pictures compared by what they show, no time measured.
- `terrain`, options `forest=false,start-phase=25,day-duration=100000`: the eye over 2.67 m of water at
  (-579.56, -155.29), looking at the shore 30 m away, 5.7° upward, at +0.05 m, +0.25 m, +1 m and +1.7 m above the
  level of the sea (the body placed, the eye read back, the body corrected by the difference).
- `water-world`, option `sky=skybox`: the eye over 3.05 m of water at (-12.94, 48.30), the same four heights. Its
  open sea moves the surface by 0.3 m: a picture of one launch is not the picture of another.
- `asset-loader`, the glass dish of the Khronos sample assets (`IridescentDishWithOlives.glb`), three pictures a
  launch.
- "Before": the binary of the engine's `a2d15a84` (the file under test is the same up to `68748ef5`) for
  `water-world` and the dish, the binary of `e0e21e2c` for `terrain`. "After": `68748ef5` plus the change, the share
  at 0.5; one more build with the share at 0.75 for `terrain`.

## Results

Before, `terrain` (a sheltered, nearly flat sea):

| Eye above the level | The streaks start at row (of 720), measured | Row where `gpScreenUV + gpOffset` passes 0.999, computed |
|---|---|---|
| +0.05 m | the eye is under a wave: the view from under the level | 519 |
| +0.25 m | 608 | 610 |
| +1.00 m | 674 to 680 | 674 |
| +1.70 m | 690 | 690 |

- Measured: the row from which the mean vertical gradient of the picture stays under its horizontal one. Computed: a
  flat surface, an index of 1.33, the ray of 0.5 m the testbed gives its sea, the vertical field of 85° of the camera.
- After, share 0.5: no upright streak in the four `terrain` pictures nor in the `water-world` ones at +1 m and
  +1.7 m (pictures and magnified crops of the last 80 rows looked at one by one); the bed is drawn down to the last
  row, a little softer there. `water-world` at +0.05 m and +0.25 m is the view from under a wave in one launch or the
  other: not compared.
- The correlation between a row and the row 10 below it, the slow part across the picture removed (1 = one row
  repeated): `terrain` +0.25 m, rows 630 to 719: 0.46 before, 0.18 after; `water-world` +1 m, rows 660 to 719: 0.46
  before, 0.14 after. On the thin bands of `terrain` at +1 m and +1.7 m (35 and 22 rows) that number does not tell
  them apart (0.44 / 0.33 and 0.37 / 0.39): there the crops are the proof.
- Share 0.75, `terrain`: no hard streak either, but the bed is visibly drawn out along the columns over the last
  rows at +0.25 m (stretched by 4 at most instead of 2).
- The glass dish: pixels whose largest channel difference is above 8 of 255, between two pictures of the "before"
  launch: 46, 47, 59 (largest 21); between "before" and "after": 798 to 855 (largest 136), of which about 800 in the
  last 80 rows, on the glass the lower edge of the picture cuts, and 47 elsewhere.
- `liminal` at its default pose, three pictures a launch: the closest "before" / "after" pair differs by 37 pixels
  (largest 12); two pictures of one launch differ by 8 601 to 26 202 (a scene which moves).
- Every launch: exit 0, 0 `VUID-`, 0 `[Error]`, "Log file closed properly", 0 "Unable to compile shader".

## Observations

- The defect is not one of the waterline: it is there for a standing eye, 30 rows high.
- The streaks are a clamp, in every engine which displaces a read in screen space: the same was reported by users of
  Unreal Engine 5's Single Layer Water.
- Not run: macOS, Windows, AMD; a material with a dispersion; a frame time (a dozen arithmetic operations per
  transmitting pixel: not measured).

## References

- `docs/subsystems/saphir/14-color-projection-code-generation.md` § The displaced read stays in the picture;
  `docs/caution-points.md` § a displaced read clamped to the edge of the picture; the item
  `docs/todo/sea-streaks-for-an-eye-at-the-waterline.md`.
