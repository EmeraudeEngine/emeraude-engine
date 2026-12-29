---
id: 2026-12-29-apple-m6-skeletal-fades-and-overlays-validation
title: The cross-fade of the skeletal clips and the clips over a part of the body, verified on macOS
date: 2026-12-29
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@e4150b8b
  emeraude-engine: develop@72b382f6
  emeraude-base: develop@2a76152
  projet-alpha.data: main@e3df506
idle: not reported (nothing was timed)
supersedes: []
tags: [validation, macos, arm64, animation, skeletal, cross-fade, overlay]
---

# The cross-fade of the skeletal clips and the clips over a part of the body, verified on macOS

## Goal

Both had only been compiled and run on Linux: do they compile, do their tests pass, do their console commands answer the same on
macOS (arm64, AppleClang, MoltenVK)? Recorded from the peer session's report, its lines quoted.

## Setup

The four heads above, trees clean before and after. Release, Debug and the ASan application tree built; the base suite in
Release and under ASan / UBSan; `GATE_SINCE=HEAD~6 python3 tools/gate/gate.py commit`; `-fsyntax-only -Wdocumentation -Werror`
on the touched units. Two launches of the testbed's `animation-debug`, the validation layer proven inserted: one driven by the
commands below, one for the two conformance tools.

## Results

- Builds: exit 0, 0 error, 0 warning (the ASan application was not launched).
- Base suite, the same line in Release and under ASan / UBSan: "3215 passed, 0 failed, 5 skipped, 0 sanitizer report(s), 0 bad
  exit(s); 3220/3220 tests ran". The four filters of the animation in one run: "[  PASSED  ] 48 tests." in both trees.
- Gate: exit 2 by the `ENV` of "build (clang)" (no clang ASan tree on that machine) and clang-tidy's 2 findings kept on purpose
  (`bugprone-easily-swappable-parameters`, the handlers of `Visual.playClip` and `Visual.playOverlay`). cppcheck 19 TUs,
  0 finding; the template guard 0 missing; every other step OK. include-what-you-use judged nothing (Linux decides for the
  shared files).
- `-fsyntax-only`: 67 units, 0 failed.
- `playClip` on a paladin with a fade of 0.5 s: at once `"fading":true`, `run_1` 0.99674 and `slash_1` 0.0032593; one second
  later `"fading":false`, `slash_1` alone, its time 1.0167.
- `playOverlay` on a revenant before `setOverlay`: refused, one `[Error]` ("The clip 'run' cannot start on the overlay 2 (no
  joints, or a wrong duration: a fade of 0.1 s, a return of 0.2 s), refused !"). After `setOverlay(2, Spine1)`: `strike_1` on the
  overlay, weight 1.0, while the main layers went on with the behaviour (`fire`, then `idle`). After `releaseOverlay`: weight
  0.0, no layer. An overlay out of range: "Argument 'overlay' expects 0 to 2, got '3'."
- First launch: exit 0, 0 `VUID-`, 1 `[Error]`, the refusal above. Second launch: "6578 checks passed, 0 failed." (console), "2458
  checks passed, 0 failed." (MCP), exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- Two pictures from the demo's own camera: normal poses, no exploded mesh, the characters about 60 pixels high. In the second
  one a brown haze covers the frame. Looked for on Linux afterwards, eleven pictures in 30 s of the same scene: the revenant's
  rockets burst on the player, who holds the camera (smoke, flame, flash, then embers). Nothing to do with the clips.
- Not run: a look at the fades and at the blows while walking, ThreadSanitizer, the frame rate.

## References

- `docs/subsystems/animations/08-skeletal-cross-fade.md`, `09-skeletal-overlays.md`; `docs/ai-runtime-control.md`.
- `2026-12-29-rtx-3070-ti-skeletal-cross-fade.md`; the testbed's `docs/rundb/2026-12-29-rtx-3070-ti-blows-over-the-gait.md`.
