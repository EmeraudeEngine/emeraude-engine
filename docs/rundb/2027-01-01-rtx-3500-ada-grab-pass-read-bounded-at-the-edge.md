---
id: 2027-01-01-rtx-3500-ada-grab-pass-read-bounded-at-the-edge
title: "The displaced read of the grab pass bounded at the edge of the picture, on Windows; the camera lot crashes at the start"
date: 2027-01-01
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, GPU NVIDIA RTX 3500 Ada Generation Laptop 12 GB"
    os: "Windows 11 Pro, build 10.0.26300"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@98cba0e89c1f84097972aa6803d67184a13c1529
  emeraude-engine: develop@96dc7a6261d3bb58e36f4a0dce493e771fbd7148
  emeraude-base: develop@aa9602ce2a72b343be40a34b36d9cd1fbb3561c1
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: unknown
supersedes: []
tags: [validation, water, ocean, refraction, grab-pass, transmission, camera, console, mcp, windows, crash, msvc]
---

# The displaced read of the grab pass bounded at the edge of the picture, on Windows; the camera lot crashes at the start

## Goal

Are the streaks over a sea gone on Windows (ray-traced lane), is a glass away from the edges unchanged, and does the
camera lot (the HDR on by default, `Camera.enableEffect`) behave as on Linux?

## Setup

- The setup of `2026-12-31-rtx-3070-ti-grab-pass-read-bounded-at-the-edge`: `terrain` at +0.25, +1 and +1.7 m, the
  glass dish of `asset-loader`, then `default` for the camera. Window-less, the validation layer loaded. Lane:
  "RayTracing (resident: ScreenSpace + RayTracing)".
- MSVC 19.44.35230 (toolset 14.44.35207), `/W4 /WX`.
- Read before each launch of the sea: processor 4 %, GPU 1 %, about 775 MiB of its memory in use; not read before the others nor
  during any. No build and no second instance beside them.
- "Before": the engine's `e0e21e2c` (base `a75349e5`, testbed `4ae6443d`); `StandardResource` is the same as in `68748ef5`.
- ⚠️ "After" is NOT the head above, which cannot start: its `CameraConsoleAdapter.cpp` was replaced by the corrected one and the
  library linked again. The bounded read is that of the head, where ONE factor bounds both axes.

## Results

- Release and Debug: 0 error, 0 warning.
- **The head crashes at every start**: 0xc0000005 in `strlen`, right after "NotifierService service up!", in the initialization
  of the scene manager; Release 2 launches of 2, Debug 1 of 1.
- Cause: MSVC lays out `constexpr std::array< Effect, 4 > Effects` wrong. In the object file, the relocations of the names of
  the elements 0, 1, 2 are at 0x190, 0x1CC, 0x208: a stride of 60 bytes for a structure of 64. 4 bytes are lost after the
  pointer to member `enable` in the elements whose pointer to member `isAllowed` and whose `settingKey` are null. The same in
  30 lines outside the project (two classes with two bases each), with `/O2` and with `/Od`; `const` in place of `constexpr` is
  right, and so is `isAllowed` as a plain function pointer. The exact trigger was not isolated further.

With the corrected file:

- Eyes read back: (-579.555481, 200.25, -155.291428), (…, 201.0, …), (…, 201.699997, …), the same before and after.
- Before: upright streaks at the three heights. After: none, the bed drawn to the last row.
- Correlation between a row and the row 10 below it, rows 630 to 709: +0.25 m 0.4646 before, 0.2364 after; +1 m 0.2934 and
  0.2991, +1.7 m 0.3176 and 0.2549.
- Thin bright wavy marks against the side edges, "after": on the left in the outer 20 columns or so, rows 630 to 680, at +0.25 m;
  fainter at +1 m, +1.7 m and on the right.
- The glass dish cut by the lower edge, pixels above 8 of 255: pictures of one launch 7 to 63 (largest 34); before / after 818 to
  881 (largest 133), 26 to 82 in rows 0 to 639 and 792 to 800 in rows 640 to 719; two "before" launches: 48.
- Camera: HDR true at the start, false then true by `enableEffect`; an unknown effect refused: "Argument 'effect' expects one of:
  HDR, Bloom, DepthOfField, MotionBlur, got 'Nothing'.". `mcp-conformance`: 2582 checks passed, 0 failed.
- The nine completed launches: exit 0, 0 `VUID-`, 0 `[Error]`, "Log file closed properly"; 0 "Unable to compile shader" in the
  four where it was counted.

## Observations

- Two green builds did not show a crash at the very start: a build alone validates nothing on another system.
- The marks of the side edges are made by the one factor of this version; each axis is bounded alone since
  (`2027-01-01-rtx-3070-ti-grab-pass-read-bounded-on-each-axis`). Not run on Windows with that correction.

## References

- `docs/caution-points.md` § MSVC lays a constexpr array of pointers to members out wrong;
  `docs/subsystems/saphir/14-color-projection-code-generation.md` § The displaced read stays in the picture; the item
  `docs/todo/sea-streaks-for-an-eye-at-the-waterline.md`.
