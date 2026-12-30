---
id: 2026-12-30-apple-m6-layered-normal-maps-and-held-axis-validation
title: macOS validation of the normal maps of the layers at a ray hit, of the held axis of a set angle and of the feet and gaze of the animation lots
date: 2026-12-30
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@04e4293c
  emeraude-engine: develop@dda33f8c
  emeraude-base: develop@dc5ffac
  projet-alpha.data: main@67173c7
idle: false
supersedes: []
tags: [validation, macos, materials, layered-material, ray-tracing, animation, set-angle, inverse-kinematics, gaze, gate, cppcheck, clang-tidy]
---

# macOS validation of the normal maps of the layers at a ray hit, of the held axis of a set angle and of the feet and gaze of the animation lots

## Goal

Do the four heads published on 2026-12-30 (the normal maps of the layers of a layered material at a ray hit; with
them the animation lots: the axis a set angle holds, the feet put on the ground, the gaze) build with AppleClang,
pass the base suite and the gate, and run without a validation error on a device which has no ray-traced lane?
Run by the macOS peer from a written request; recorded here from its report. Whether the machine was idle was not
stated (`idle: false`): nothing of this run is a cost.

## Setup

- The four heads above, read with `git log -1`, the trees clean; five trees reconfigured (arm64).
- Release and Debug builds, the application's ASan tree built (not run); AppleClang `-fsyntax-only
  -Wdocumentation -Werror` on the touched units and those which include a touched header.
- The base suite in Release and under ASan / UBSan.
- `GATE_SINCE=HEAD~4 gate.py commit`, cppcheck 2.22.0 (`HEAD~4`: base `a7e897b`, engine `d71c90c5`, projet-alpha
  `2c8b298`).
- Release, window-less, its own ports, configuration, cache and CEF folders. Seven launches of the testbed:
  `terrain` twice, `animation-debug` with `model=turning-parts` three times, with `model=uneven-ground`, with
  `model=gaze`. The validation layer proven loaded on each.

## Results

### Builds

- Release, Debug: exit 0, 0 error, 0 warning. The application's ASan tree too (built, not run).
- So the `static_assert` on `MaxProgramLiteralBytes` holds and there is no `-Woverlength-strings`.
- AppleClang `-fsyntax-only -Wdocumentation -Werror` on 210 touched / including units: 0 failed.

### The base suite

- Release: 3355 passed, 0 failed, 5 skipped, 3360/3360 ran. ASan / UBSan: the same counts, 0 sanitizer report,
  0 bad exit.
- Run by name in Release, all OK: `MathTransformAngle.TheAxisDoesNotWanderInTheLongRun`,
  `.WhoTurnsTheThingMeanwhileIsFollowed`, `.AnotherAxisStartsFromThePresentOrientation`; `MathQuaternion/0` and
  `/1` `FromMatrixKeepsTheAxisNearHalfATurn` and `FromMatrixIsUnchangedUnderAThirdOfATurn`.
- The peer's own probe, 64 random facings, 216000 cycles, axis Z, no frame between: `withAngleAbout()` fed with its
  own result, 43 at or over 1e-3, worst 0.0268338; `HeldAxis`, 0 of 64, worst 8.68145e-07.

### The gate

- EXIT=2, from two steps.
- FAIL clang-tidy: "tidy: 34 TU(s), 1 finding(s) on the changed lines", the expected one: `LayerRulesGLSL.hpp:246`,
  "macro 'EMEN_LAYER_BEND_GLSL' used to declare a constant; consider using a 'constexpr' constant
  [cppcoreguidelines-macro-usage]". No other. The 15 findings of `FBXParser.cpp` do not appear: that file is not in
  the `HEAD~4` range. Review list: 420 findings on unchanged lines, counted by check, not read through.
- ENV builds (clang): no such tree on this machine.
- Every other step OK. cppcheck 6 + 16 + 11 units, 0 finding (`TemplateInstantiation.mac.mm` not checked:
  Objective-C++). include-what-you-use judged nothing: "62 touched shared file(s) not judged here: Linux decides
  for them".

### The launches

Every launch: exit 0, the layer proven loaded, 0 `VUID-`, 0 `UNASSIGNED`, 0 `[Error]` in the streams and the
journal, 0 `[Fatal]`, "Log file closed properly" present.

- `terrain`, default options: the ground is in layers, the forest drawn (one picture, no earlier one at that pose).
  With `day-duration=100000,start-phase=25,forest=false,clouds=false`, eight rock poses beside the peer's pictures
  of the triplanar lot at the same poses: by eye the rock faces are the same (relief, highlights, tiling); not a
  pixel comparison (those pictures had the clouds on and predate several lots). Start pose and wet shore beside
  the previous lot's: the same ground, only the waves differ. The five `getLayeredMaterialLayersAt` answers are
  identical to the previous lot's.
- Bindless table: "Reduced to 1D[32], 2D[908], 3D[64], Cube[128], CubeArray[32], 2DArray[16]", unchanged.
- "Lanes resident: ScreenSpace ONLY": the normal maps at a ray hit are compiled in C++ and never run on this
  machine.
- `animation-debug model=turning-parts`: 2475 readings over 312 s, cycles 789 to 19086. The wheel,
  `worldBackward` against the direction it was built with: first 0.0000012°, last 0.0000019°, worst 0.0000052°,
  while its upward y covers −1.000 to 1.000. The hinge, its own X axis against the world's: worst 0.0000000°, its
  upward y from 0.000 to 1.000. The sign is a static entity: no number read; two pictures at the same phase, at the
  start and at the end, show wheel, drawbridge and sign in the same place. (The first two launches measured
  nothing: the peer's script asked for a node "Wheel", the node is "Wheel68".)
- `animation-debug model=uneven-ground`: the paladin of the near lane reads feet applied 1.0 in 14 of 14 readings,
  `bodyShift` from −0.10875 to 0.0018997 m; the one left to the clips 0.0 in 14 of 14. In the pictures the near
  one's feet lie on the ramp, the steps and the tiles (by eye at 1280 × 720, no distance measured).
- `animation-debug model=gaze`: the watcher applied 1.0 and watching true in every reading looked at, the witness
  0.0 and false. In the pictures the green rod follows the ball to both sides, up and down; the yellow one does
  not. The fox watches too (applied 1.0).
- Captures: 43 added by the runs, 43 deleted, each proven by sha256.

## Observations

Seen by the peer in its pictures, the cause not looked for, none claimed as new:

- the comb of thin lines on the sand along the foam (wet-shore pose) is still there, fainter in this picture (the
  item `sea-streaks-for-an-eye-at-the-waterline` holds the streaks of the sea; whether this is the same was not
  established);
- `uneven-ground`: a broken dotted outline trails the paladin, his sword and his shield when he moves, and stays
  on the ground just behind him;
- `uneven-ground`: dark smudges in regular rows on the tilted tiles, also when nobody is near them (contact
  shadows or ambient occlusion are the peer's guess only).

The axis of a set angle, which wandered under MSVC before the held axis (the Windows run of the same day), holds
on arm64 to 5.2e-6° over 19000 cycles.

## References

- Graphics doc 63 (`docs/subsystems/graphics/63-layered-materials.md`) § What the rays see, § Proof.
- The Linux runs of the same lots: `2026-12-30-rtx-3070-ti-layered-normal-maps-at-a-hit`,
  `2026-12-30-rtx-3070-ti-axis-of-a-set-angle`, `2026-12-30-rtx-3070-ti-feet-on-the-ground-cost`,
  `2026-12-30-rtx-3070-ti-gaze`.
- The Windows run which found the wandering axis: `2026-12-30-multi-layered-rays-validation-on-windows`.
